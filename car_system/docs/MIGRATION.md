# Migration from status_display

## 0. Rules
- c code only, no c++ classess
- avoid using 3rd party libriaries, this should be bare bones firmware (except for needed esp-idf framework)
- strictly follow rules in docs/CODE_RULES.md

## Progress

| Phase | Implementation | Verification |
| --- | --- | --- |
| 1. Display bring-up | Complete | Solid colors and orientation passed on hardware |
| 2. Draw the dashboard | Complete | Host checks passed. Five-frame comparison pending |
| 3. Touch | Complete | S3 build and host checks passed. Touch works on the board |
| 4. VE.Direct | Complete | Synthetic replay passed. Captured frames and wiring pending |
| 5. Menu subsystem | Complete | Menu operation confirmed. Host checks passed for taps, holds, colour changes and timeouts |
| 6. FreeRTOS tasks and watchdog | Complete | S3 and C6 builds and host replay passed. Hardware load and reset checks pending |
| 7. Deployment and CAN | Planned | Verify role-specific builds, two publishers on one bus and recovery after disconnects |

## 1. Display bring-up — complete

The S3 board profile uses the Waveshare ESP32-S3-Touch-LCD-1.28 pinout
and a 240 × 240 GC9A01A panel. The exact board revision and original
TFT_eSPI setup remain unconfirmed.

The C driver uses ESP-IDF GPIO and SPI to initialize the panel and transfer
RGB565 rows through a reusable DMA buffer. The physical display passed
the solid-color and orientation tests. A one-pixel circular outline sits
four pixels inside the edge so the round screen shows the full ring.

## 2. Draw the dashboard — complete

The S3 cycles through five fixed readings every three seconds. The C renderer
uses the original clockwise arc, thresholds, bitmap glyphs and centered labels.
Host checks passed for empty and full charge, negative current, rounding,
color thresholds and clearing shorter labels. Compare the five frames against
the original display on hardware before connecting a shunt.

## 3. Touch — complete

The C driver uses ESP-IDF I2C and GPIO. The [Waveshare pin table](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.28)
matches SDA 6, SCL 7, reset 13 and interrupt 5. The driver reports press
and release events after 50 ms of stability. The menu uses the press
coordinates to select a button and the release to complete a short tap.

The S3 build and host checks for bouncing, held and repeated contacts passed.
Touch operation was confirmed on the physical board.

## 4. VE.Direct — complete

UART1 uses 19200 baud, 8N1 with RX 18 and TX 17 in the S3 profile. The
parser publishes V, I and SOC together after the byte sum passes modulo 256.
The dashboard switches from demo to the latest validated sample at redraw.
Host replay in tests/vedirect.c passed every split, corruption and overflow
recovery using synthetic data. Confirm wiring and replay a real capture.

Separate the C parser from UART access. Review VeDirect.cpp, CircularBuffer.cpp
and StateData.h for field units and update rules. Replay captured frames with
split reads, overflow, bad checksums and recovery. Publish complete validated
samples. Verify the existing 19200 baud connection on RX 18 and TX 17
against the wiring. Keep those pins in the board profile.

## 5. Menu subsystem — complete

The menu uses the debounced touch events from section 3 to navigate between
the home (status) screen, the lights menu and the RGB colour submenu.
The firmware stores light settings in memory. Physical switching requires
the vehicle's output mapping or control protocol.

### Layout and actions

Arrange four rounded rectangular buttons along an arc in each menu, one
per quadrant. Give each button a recognisable icon. Invert the background
of each active light or colour button to show its current state.

| Lights menu button | Tap action |
| --- | --- |
| Rear cargo white light | Toggle the white light. |
| Rear cargo RGB LED strip | Open the RGB colour submenu. |
| Roof rack side lights | Toggle the side lights together. |
| All lights off | Turn off all lights, including the RGB strip. |

Use one button each for white, orange, blue and red in the RGB submenu.
Tap a colour to turn on the strip in that colour. Tap a different colour
to switch colours. Tap the active colour again to turn the strip off.
Update the button backgrounds after each change.

### Touch and timeout

- Open the lights menu on a stable press anywhere on the home screen.
  Consume that contact so its release cannot activate a menu button.
- In either menu, activate a button once on release after a short tap.
  Each new tap on a toggle alternates between on and off.
- Hold anywhere in a menu for 2 seconds to go back one level. Return from
  the RGB submenu to the lights menu or from the lights menu to home.
  Handle the hold once and consume the release.
- Start a 20-second inactivity timer on each menu entry, including when
  returning from the submenu. Reset it on every touch. Return directly
  to home from either menu after 20 seconds without a touch.
- Draw the remaining time as a border around the buttons. Match the size,
  shape and colour of the home screen charge percentage arc. Shorten the
  arc as time elapses and restore its full length when the timer resets.

### Verify

Menu operation was confirmed. Host checks verified that opening the menu
preserves light settings, repeated taps toggle lights, colour changes update
the strip setting and All lights off clears every setting. A hold over a
button returned one level without activating it. The countdown reset on
touch and navigation, and both menus timed out to home.

## 6. FreeRTOS tasks and watchdog

On S3 the touch reader runs at priority 3 and queues up to 16 timestamped
edges. The VE.Direct reader runs at priority 2 and publishes the latest
sample. The display task runs at priority 1 and owns menu timing and SPI.
Each worker has 4096 bytes of stack and can run on either core.

After the display signals SPI readiness, main runs at priority 0. On both
targets the watchdog monitors main and each idle task. Main feeds every
second. A five-second timeout triggers panic and reboot.

Review all background work in app_main and the components. Move touch
processing, menu timing, display updates and any other ongoing work into
FreeRTOS tasks where needed. Reuse existing tasks, including the VE.Direct
UART receiver. Keep display writes in one task.

Set priorities according to response deadlines. Check that touch and UART
processing stay responsive during redraws. Use queues, notifications or
timed waits to block between updates. Measure stack usage under load and
adjust stack sizes and core affinity where needed. Check task creation
results before starting supervision.

After startup, run the watchdog loop in app_main. Use the ESP-IDF Task
Watchdog Timer (TWDT) with a timeout that allows normal scheduling delays.
Enable panic and reboot on timeout. Monitor the idle task on each active
core and subscribe the main task. Give the main task a low priority so
it cannot mask starvation by higher-priority work.

Feed the watchdog from the main loop with esp_task_wdt_reset(), then block
with vTaskDelay() for an interval well below the timeout. If background
work monopolises a core, the missed feed or idle check must trigger a
board reset. See the [ESP-IDF watchdog guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/wdts.html).

### Verify

Record the minimum unused stack in bytes with uxTaskGetStackHighWaterMark
on each task during the load test. Check the touch, vedirect, display and
main tasks on S3 and main on C6.

Run continuous UART traffic, repeated touches and redraws together.
Check for missed input, stack headroom and unexpected resets. On a test
build without a debugger attached, run a higher-priority task without
yielding on each core in turn. Confirm a watchdog reset and normal startup
after each test. Remove the fault injection before deployment.

## 7. Deployment and CAN

Use independent ESP-IDF components under components/ with C headers and
explicit dependencies. Select the application role independently of chip
through project Kconfig and CMake. Keep board pin assignments separate
from the display, parser and transport. Give each role its own build and
configuration paths before supporting multiple roles on one chip.

Start with a local display and shunt. Then add a shunt publisher and a
display receiver using ESP-IDF TWAI and external CAN transceivers. Define
node IDs, frame layout, units, byte order and stale-data handling before
integration. Verify two publishers on one bus, disconnects and recovery.
Build the parser for both chips and confirm the publisher builds without
display hardware dependencies.
