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
    /* GPIO16 drives IO board output 1. Its own pin lets the controller
     * hold a steady on/off level or send timed colour data to a WS2812B
     * LED string independently of the other outputs. */
    IO_OUTPUT_1 = 16,
    /* GPIO17 drives IO board output 2. A separate pin lets this channel
     * switch a device on or off or send WS2812B LED colour data while
     * output 1 serves a different device. */
    IO_OUTPUT_2 = 17,
    /* GPIO18 receives VE.Direct text on serial port UART1 so the
     * controller can read battery measurements from the shunt. */
    VE_RX = 18,
    /* GPIO21 drives IO board output 3. This dedicated pin lets the
     * controller switch a device on or off or send colour data to a
     * third WS2812B LED string when all three outputs drive LEDs. */
    IO_OUTPUT_3 = 21,
    /* GPIO33 reads the single C contact as a digital level. The external
     * 10 kΩ pull-up holds the open contact high while the 100 nF capacitor
     * filters brief disturbances. Closing C grounds the pin for a low level. */
    SWITCH_C = 33,
};
