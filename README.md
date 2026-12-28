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

## ESP32-S3 battery source

Bluetooth Instant Readout is the default. Enable Instant Readout in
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

For an existing configuration using Instant Readout, enable Bluetooth and
select NimBLE under **Component config → Bluetooth**.

## Waveshare ESP32-S3 GPIO assignments

Each of the IO board's four outputs can carry WS2812B LED data or a
steady on/off signal.

| GPIO | Function |
|---|---|
| 15 | Switches A and B, ADC2 channel 4 |
| 16 | Switches C and D, ADC2 channel 5 |
| 17 | IO board output 1 |
| 18 | IO board output 2 |
| 21 | IO board output 3 |
| 33 | IO board output 4 |

### Output modes

In ESP-IDF menuconfig, open **CarControl outputs** and set each output's
WS2812B pixel count independently. Rebuild and flash after changing modes.

- Zero selects active-high on/off. Outputs 2–4 default to zero.
- Enter 1–300 for a WS2812B strip. Output 1 defaults to 300 pixels.
  Set the actual length to reduce transmission time.

Switch 1 (A) sets output 1 to full white. Switch 2 (B) selects half-bright
red. White takes priority when both close. Opening both turns the strip off.
In digital mode either switch drives output 1 high.

Switch 3 (C) enables output 2. Switch 4 (D) enables outputs 3 and 4.
These outputs use full white when configured as strips and turn off
when their assigned switch opens.
The touchscreen light menu stores separate settings.

### Two shared switch inputs

GPIO15 and GPIO16 are adjacent on the header. GPIO33 supports digital
output but lacks an ADC channel. Disconnect the old switch C circuit
from GPIO33 before using output 4.

Build the circuit below twice, once for GPIO15 with A and B and once
for GPIO16 with C and D. Use separate 1% resistors and a separate
100 nF capacitor for each input. The firmware disables internal pulls.
The debug screen displays both voltages and all four switch states.

```text
3.3 V ── 10 kΩ ──┬── GPIO15
                 ├── 10 kΩ ── Switch A ── GND
                 ├── 4.7 kΩ ─ Switch B ── GND
                 └── 100 nF ───────────── GND
```

| A or C | B or D | Nominal voltage | Starting detection range |
|---|---|---:|---:|
| Open | Open | 3.30 V | Above 2.40 V |
| Closed | Open | 1.65 V | 1.35–2.40 V |
| Open | Closed | 1.06 V | 0.93–1.35 V |
| Closed | Closed | 0.80 V | Below 0.93 V |

Use 12 dB ADC attenuation and verify the thresholds against measured
voltages. Average several readings and debounce for about 20 ms.
