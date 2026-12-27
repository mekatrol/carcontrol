# car_system

Open this directory as the VS Code workspace. The tasks use ESP-IDF (tested with
6.0.2). The script discovers the versioned installation under ~/.espressif
or uses an ESP-IDF shell or ESP_IDF_EXPORT_SH.

1. Run **Select target** and choose esp32s3 for the Waveshare display or
   esp32c6 for a C6 board. Selection persists locally in .car-target.
2. Run **Clean** to clear generated build files for that chip, then **Build**.
   Each chip has its own build directory and sdkconfig.
3. Run **Flash and Monitor** with the board's USB Serial/JTAG port.
   The prompt defaults to /dev/ttyACM0. Flash builds automatically.
   **Flash**, **Monitor** and **Clean, Build, and Flash** are also available.
4. On the S3, check for black, white, red, green, blue, then a white circle with red above, green left, blue below and white right. On the C6, check for a line like `car_system esp32c6 heartbeat 0` with an increasing
   counter each second. Press Ctrl+] to exit the monitor.

The C entry point in main is shared by both chips. See
[the migration plan](docs/MIGRATION.md) for module and deployment choices.
