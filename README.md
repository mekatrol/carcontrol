# car_system

Open this directory as the VS Code workspace. The tasks use ESP-IDF
6.0.2. The script discovers the versioned installation under ~/.espressif
or uses an ESP-IDF shell or ESP_IDF_EXPORT_SH.

1. Run **Select target** and choose esp32s3 for the
   [Waveshare ESP32-S3-Touch-LCD-1.28](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.28) or
   esp32c6 for a C6 board. Selection persists locally in .car-target.
2. Run **Clean** to clear generated build files for that chip, then **Build**.
   Each chip has its own build directory and sdkconfig.
3. Run **Flash and Monitor** with the board's USB Serial/JTAG port.
   The prompt defaults to /dev/ttyACM0. Flash builds automatically.
   **Flash**, **Monitor** and **Clean, Build, and Flash** are also available.
4. On the S3, check for black, white, red, green, blue, then a white circle with red above, green left, blue below and white right. On the C6, check for a line like `car_system esp32c6 heartbeat 0` with an increasing
   counter each second. Press Ctrl+] to exit the monitor.

The C entry point in main is shared by both chips.

## ESP32-S3 battery source

The battery monitor uses Bluetooth Instant Readout. Enable Instant Readout in
VictronConnect and copy the SmartShunt advertising key from Product info.
In the local `sdkconfig.esp32s3` file, set `CONFIG_CAR_SHUNT_KEY` to the
32 hexadecimal digits without spaces. Set `CONFIG_CAR_SHUNT_MAC` to the
Bluetooth address of your shunt, using `AABBCCDDEEFF` or `AA:BB:CC:DD:EE:FF`.
Keep both values inside double quotes. The key is stored in the firmware.

To find the address, leave the MAC empty and run **Flash and Monitor**
with only your shunt nearby. Copy the address from the `instant: SmartShunt
candidate MAC=` line, save the file and flash again. Discovery mode lists
addresses without decrypting measurements. The red warning appears until
a valid reading arrives and after five seconds without updates.

## Waveshare ESP32-S3 GPIO assignments

Wire each switch directly between its input and board GND. Internal pull-ups hold
open inputs high. Closing a switch pulls its input low. The firmware
debounces each input independently for 20 ms.

| GPIO | Connection |
|---|---|
| 15 | Switch 1 to GND |
| 16 | Switch 2 to GND |
| 17 | IO board output 1 to WS2812B data input |

| Switch 1 | Switch 2 | All pixels |
|---|---|---|
| Open | Open | Off |
| Closed | Open | White at 100% |
| Open | Closed | Red at 50% |
| Closed | Closed | Red at 100% |

The controller continuously refreshes every pixel, including when off.
The strip stays off while either input is unqualified at startup.

The debug screen shows both debounced switch states. In ESP-IDF menuconfig,
set **CarControl outputs** → **Output 1 WS2812B pixel count** to the actual
strip length (1–60, default 60). Rebuild and flash after changing it.
