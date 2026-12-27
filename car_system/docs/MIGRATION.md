# Migration from status_display

## 1. Display bring-up

Confirm the exact Waveshare revision, panel controller, SPI pins, reset,
backlight polarity and power sequence against the schematic and the active
TFT_eSPI setup. The sketch specifies 240 × 240 and rotation zero.
Record the wiring in the S3 board profile.

Implement a C panel driver using ESP-IDF GPIO and SPI. Send the vendor
initialization sequence, set a pixel window and transfer RGB565 rows.
Use a small reusable DMA-capable buffer. Verify black, white, primary colors,
orientation marks and a one-pixel border on the physical display.

## 2. Draw the dashboard

Use arc.cpp and TextString.cpp as behavior references. Draw the capacity
arc and centered charge, current and voltage labels using original bitmap
digits and unit glyphs. Test with fixed values before connecting a shunt.
Check empty and full charge, negative current, rounding and shorter labels
replacing longer ones. Compare the result against the original display.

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
