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
};
