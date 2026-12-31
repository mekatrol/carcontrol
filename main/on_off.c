#include "on_off.h"
#include "driver/gpio.h"

/* Prepare the worker-owned board GPIO pin once at boot. Abort on errors because an unconfigured pin cannot reliably control its load. */
void on_off_init(int pin) {
	/* Preload low before enabling the driver to avoid a startup pulse. */
	on_off_set(pin, false);
	ESP_ERROR_CHECK(gpio_set_direction(pin, GPIO_MODE_OUTPUT));
}

/* Apply enabled to the assigned board GPIO pin during each worker cycle. Return after the synchronous write or abort if the load could stay stale. */
void on_off_set(int pin, bool enabled) {
	/* The boolean maps directly to the active-high driver's binary level. */
	ESP_ERROR_CHECK(gpio_set_level(pin, enabled));
}
