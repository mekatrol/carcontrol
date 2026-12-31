#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "output_config.h"
#include "on_off.h"
#include "switches.h"
#include "ws2812b.h"
#include <stdlib.h>

enum {
	/* Reserve 4096 bytes for driver setup and transmission calls. */
	STACK_BYTES = 4096,
	/* Match the sampler's priority so display traffic cannot delay switching. */
	PRIORITY = 2,
	/* Two ticks guarantee one full tick low for the 280 µs strip latch and let other tasks run even with only switched loads. */
	POLL_TICKS = 2,
};

/* Own all configured pins for life. FreeRTOS supplies a NULL context pointer. Allocate one driver slot per profile entry at startup. Abort on allocation or hardware failure because stale loads cannot be managed safely. Each cycle waits up to 100 ms per strip plus two ticks. Never returns. */
static void drive(void *) {
	/* Keep independent transmitter handles so strips can use different pins. */
	ws2812b_t *strips = calloc(output_count, sizeof(*strips));
	if (!strips) {
		abort();
	}

	/* Prepare each assigned pin before applying the open-input startup state. */
	for (size_t i = 0; i < output_count; ++i) {
		const output_config_t *output = &output_profile[i];
		switch (output->type) {
			case OUTPUT_ON_OFF:
				on_off_init(output->pin);
				break;
			case OUTPUT_WS2812B:
				ws2812b_init(&strips[i], output->pin);
				break;
		}
	}

	/* Clear retained colours before reading inputs because strips can stay powered across a reboot. Use one snapshot for every pin in a cycle. */
	unsigned mask = 0;
	for (;;) {
		/* Refresh every load to restore corrupted frames even without input changes. */
		for (size_t i = 0; i < output_count; ++i) {
			const output_config_t *output = &output_profile[i];
			switch (output->type) {
				case OUTPUT_ON_OFF:
					on_off_set(output->pin, output->settings.enabled[mask]);
					break;
				case OUTPUT_WS2812B: {
					/* Apply this strip's supply limit before encoding its selected colour. */
					const unsigned count  = output->settings.strip.count;
					const pixel_t  colour = pixel_limit_current(output->settings.strip.colours[mask], count, output->settings.strip.channel_ma, output->settings.strip.budget_ma);
					ws2812b_send(&strips[i], count, colour);
					break;
				}
			}
		}

		/* Share the latch delay across strips and default to open inputs because an unqualified read leaves the mask untouched. */
		vTaskDelay(POLL_TICKS);
		mask = 0;
		switches_read(&mask);
	}
}

/* Launch the sole output owner once during boot. Return after task creation without waiting for hardware setup. Abort if the scheduler cannot allocate the worker because no other task can update the pins. */
void outputs_start() {
	/* Identify the task in scheduler diagnostics to trace output delays. */
	static const char name[] = "outputs";
	if (xTaskCreate(drive, name, STACK_BYTES, NULL, PRIORITY, NULL) != pdPASS) {
		abort();
	}
}
