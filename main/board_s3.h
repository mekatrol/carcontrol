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
	/* GPIO15 senses switch 1 to ground so white can be selected independently. */
	SWITCH_WHITE_PIN = 15,
	/* GPIO16 senses switch 2 to ground so red has its own input. */
	SWITCH_RED_PIN = 16,
	/* GPIO17 sends pixel data through IO board output 1 to the strip. */
	IO_OUTPUT_1 = 17,
};
