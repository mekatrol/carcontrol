# car_system

Open this directory as the VS Code workspace. The tasks use ESP-IDF (tested with
6.0.2). The script discovers the versioned installation under ~/.espressif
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

The C entry point in main is shared by both chips. See
[the migration plan](docs/MIGRATION.md) for module and deployment choices.

## Waveshare ESP32-S3 GPIO assignments

Each of the IO board's four outputs can carry WS2812B LED data or a
steady on/off signal. This pin assignment uses outputs 1–3 and leaves
output 4 unassigned.

| GPIO | Function |
|---|---|
| 15 | Switches A and B, ADC2 channel 4 |
| 16 | IO board output 1 |
| 17 | IO board output 2 |
| 18 | UART1 RX for VE.Direct shunt text |
| 21 | IO board output 3 |
| 33 | Switch C, digital input with pull-up |

Confirm that GPIO33 is exposed and free on your board revision. Connect
switch C between GPIO33 and ground. A low reading means closed.

### Shared input on GPIO15

Use a 10 kΩ pull-up to 3.3 V and a 100 nF capacitor to ground. Connect
GPIO15 to ground through two separate branches, one with a 10 kΩ resistor
in series with switch A and one with a 4.7 kΩ resistor in series with
switch B. Use 1% resistors and disable the internal pulls.

```text
3.3 V ── 10 kΩ ──┬── GPIO15
                 ├── 10 kΩ ── Switch A ── GND
                 ├── 4.7 kΩ ─ Switch B ── GND
                 └── 100 nF ───────────── GND
```

| Switch A | Switch B | Nominal voltage | Starting detection range |
|---|---|---:|---:|
| Open | Open | 3.30 V | Above 2.40 V |
| Closed | Open | 1.65 V | 1.35–2.40 V |
| Open | Closed | 1.06 V | 0.93–1.35 V |
| Closed | Closed | 0.80 V | Below 0.93 V |

Use 12 dB ADC attenuation and verify the thresholds against measured
voltages. Average several readings and debounce for about 20 ms.
