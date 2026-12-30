#include "switches.h"
#include "board_s3.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdlib.h>

enum {
	/* Poll every 5 ms to observe several readings per debounce interval. */
	POLL_MS = 5,
	/* Require 20000 microseconds of agreement to reject contact bounce. */
	STABLE_US = 20000,
	/* Reserve 4096 bytes for GPIO setup and logging calls. */
	STACK_BYTES = 4096,
	/* Priority 2 allows sampling during priority 1 screen updates. */
	PRIORITY = 2,
	/* Bit two lies outside the two contact bits so startup stays pending. */
	UNKNOWN = 4,
	/* Two independent pins allow simultaneous closures. */
	INPUTS = 2,
};

/* Publish both contacts together so display and strip tasks see coherent states. */
static atomic_uint state = UNKNOWN;

/* Copy the stable two-switch mask into caller-owned writable storage without waiting.
   Return false before qualification or for a null destination. */
bool switches_read(unsigned *mask) {
	/* Take one snapshot because the sampler may publish concurrently. */
	unsigned value = atomic_load(&state);
	if (!mask || value == UNKNOWN) {
		return false;
	}
	*mask = value;
	return true;
}

/* Sample both ground-connected switches for the application lifetime.
   FreeRTOS passes unused as NULL. Abort if pin setup fails because floating
   inputs could light the strip. Yield between polls and never return. */
static void sample(void *unused) {
	(void)unused;
	/* Pair each pin with its closure bit so the strip can distinguish colours. */
	const int pins[INPUTS] = { SWITCH_WHITE_PIN, SWITCH_RED_PIN };
	const unsigned bits[INPUTS] = { SWITCH_WHITE, SWITCH_RED };
	/* Keep separate timers so bounce on one pin cannot delay the other. */
	unsigned candidate[INPUTS] = { UNKNOWN, UNKNOWN };
	unsigned stable[INPUTS] = { UNKNOWN, UNKNOWN };
	int64_t since[INPUTS] = { 0 };
	for (unsigned i = 0; i < INPUTS; ++i) {
		/* Hold open contacts high internally so grounding the pin reads low. */
		ESP_ERROR_CHECK(gpio_set_direction(pins[i], GPIO_MODE_INPUT));
		ESP_ERROR_CHECK(gpio_set_pull_mode(pins[i], GPIO_PULLUP_ONLY));
	}

	for (;;) {
		/* Time each uninterrupted level so scheduling jitter cannot shorten debounce. */
		unsigned combined = 0;
		for (unsigned i = 0; i < INPUTS; ++i) {
			/* Clear the bit for an open contact so only closures select colours. */
			unsigned next = gpio_get_level(pins[i]) ? 0 : bits[i];
			int64_t now = esp_timer_get_time();
			if (next != candidate[i]) {
				/* Restart timing on every edge to reject contact bounce. */
				candidate[i] = next;
				since[i] = now;
			} else if (now - since[i] >= STABLE_US) {
				/* Accept sustained changes so brief pulses cannot flash the strip. */
				stable[i] = next;
			}
			combined |= stable[i];
		}
		/* Wait for both pins so startup cannot report guessed closures. */
		if (!(combined & UNKNOWN)) {
			atomic_store(&state, combined);
		}
		/* Yield for at least the poll interval despite tick rounding. */
		vTaskDelay(pdMS_TO_TICKS(POLL_MS) + 1);
	}
}

/* Launch the sole GPIO owner once at boot without waiting for readings.
   Abort if allocation fails because no task could publish contact states. */
void switches_start(void) {
	/* Identify the reader in scheduler diagnostics to trace sampling delays. */
	static const char name[] = "switches";
	if (xTaskCreate(sample, name, STACK_BYTES, NULL, PRIORITY, NULL) != pdPASS) {
		abort();
	}
}
