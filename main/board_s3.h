#pragma once

/* Waveshare ESP32-S3-Touch-LCD-1.28, GC9A01A. GPIO12 is unused for writes. */
enum {
    /* GPIO2 drives the active-high LED enable so startup can stay dark. */
    LCD_LIGHT = 2,
    /* GPIO8 distinguishes register addresses from their payloads. */
    LCD_DC = 8,
    /* GPIO9 selects the panel during each SPI transfer. */
    LCD_CS = 9,
    /* GPIO10 clocks each serial bit into the controller. */
    LCD_CLOCK = 10,
    /* GPIO11 carries outgoing commands and pixels. */
    LCD_DATA = 11,
    /* GPIO14 resets the controller independently of touch. */
    LCD_RESET = 14,
    /* GPIO6 carries bidirectional data on the shared sensor bus. */
    TOUCH_SDA = 6,
    /* GPIO7 clocks the shared bus to synchronize register reads. */
    TOUCH_SCL = 7,
    /* GPIO13 resets touch independently of the display. */
    TOUCH_RESET = 13,
    /* GPIO5 signals new reports so idle reads can sleep. */
    TOUCH_IRQ = 5,
    /* GPIO15 feeds channel 4 of the second analog-to-digital converter.
     * A 10 kΩ resistor pulls the input toward 3.3 V. Closing switch A
     * connects it to ground through 10 kΩ and closing B uses 4.7 kΩ.
     * These paths give four distinct voltages so one pin can report
     * either switch, both switches, or neither. */
    SWITCH_AB_ADC = 15,
    /* GPIO16 feeds ADC2 channel 5 beside GPIO15. The same resistor
     * network gives C and D four voltage levels independent of A and B. */
    SWITCH_CD_ADC = 16,
    /* GPIO17 carries output 1 so its on/off level or LED data can
     * be controlled independently of the other channels. */
    IO_OUTPUT_1 = 17,
    /* GPIO18 carries output 2 so its on/off level or LED data can
     * be controlled independently of the other channels. */
    IO_OUTPUT_2 = 18,
    /* GPIO21 carries output 3 so its on/off level or LED data can
     * be controlled independently of the other channels. */
    IO_OUTPUT_3 = 21,
    /* GPIO33 carries output 4 so its on/off level or LED data can
     * be controlled independently of the other channels. */
    IO_OUTPUT_4 = 33,
};
