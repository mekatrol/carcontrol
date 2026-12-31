#pragma once
#include "pixel.h"
#include "switches.h"
#include <stddef.h>

enum {
	/* Both input bits set give the highest index, so include zero for open inputs. */
	OUTPUT_STATES = (SWITCH_WHITE | SWITCH_RED) + 1,
};

typedef enum {
	/* Drive a steady GPIO level for a switched load. */
	OUTPUT_ON_OFF,
	/* Send a uniform colour to a chain of addressable LEDs. */
	OUTPUT_WS2812B,
} output_type_t;

typedef struct {
	/* Board-approved GPIO number, unique per entry to prevent competing drivers. */
	int pin;
	/* Select the hardware driver and the matching settings below. */
	output_type_t type;
	union {
		/* Active-high levels indexed by stable switch mask, including startup zero. */
		bool enabled[OUTPUT_STATES];
		/* Strip settings used only for addressable lights. */
		struct {
			/* Physical pixel count from 1 through 60 to size each frame. */
			unsigned count;
			/* Positive milliamps per full emitter for estimating the load. */
			uint16_t channel_ma;
			/* Positive total milliamps available to this strip for brightness limiting. */
			uint16_t budget_ma;
			/* Uniform RGB values (0–255 per channel) indexed by switch mask. */
			pixel_t colours[OUTPUT_STATES];
		} strip;
	} settings;
} output_config_t;

/* Read the immutable boot profile for the worker lifetime so each pin has one owner. */
extern const output_config_t output_profile[];
/* Number of entries in the boot profile for bounded iteration. */
extern const size_t output_count;
