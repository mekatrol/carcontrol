# Migration from status_display

## 0. Rules
- c code only, no c++ classess
- avoid using 3rd party libriaries, this should be bare bones firmware (except for needed esp-idf framework)

## 1. Display bring-up — complete

The S3 board profile uses the Waveshare ESP32-S3-Touch-LCD-1.28 pinout
and a 240 × 240 GC9A01A panel. The exact board revision and original
TFT_eSPI setup remain unconfirmed.

The C driver uses ESP-IDF GPIO and SPI to initialize the panel and transfer
RGB565 rows through a reusable DMA buffer. The physical display passed
the solid-color and orientation tests. A one-pixel circular outline sits
four pixels inside the edge so the round screen shows the full ring.

## 2. Draw the dashboard — implemented, physical comparison pending

The S3 cycles through five fixed readings every three seconds. The C renderer
uses the original clockwise arc, thresholds, bitmap glyphs and centered labels.
Host checks passed for empty and full charge, negative current, rounding,
color thresholds and clearing shorter labels. Compare the five frames against
the original display on hardware before connecting a shunt.

## 3. Touch

Port CST816S.cpp and touch.cpp behavior with ESP-IDF I2C and GPIO.
Verify SDA 6, SCL 7, reset 13 and interrupt 5 against the board. Debounce
presses and trigger one redraw per new press. Test held and repeated touches.

## 4. VE.Direct

Separate the C parser from UART access. Review VeDirect.cpp, CircularBuffer.cpp
and StateData.h for field units and update rules. Replay captured frames with
split reads, overflow, bad checksums and recovery. Publish complete validated
samples. Verify the existing 19200 baud connection on RX 18 and TX 17
against the wiring. Keep those pins in the board profile.

## 5. Deployment and CAN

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
