#pragma once
#include <stdint.h>

enum {
	/* Each colour byte reaches full intensity at 255 because all eight bits are set. */
	FULL = 255,
	/* Round half of 255 upward to 128 to approximate half intensity. */
	HALF = 128,
	/* Zero intensity on all three components extinguishes the strip. */
	BLACK = 0,
};

/* Group independent intensities so brightness can change uniformly. */
typedef struct {
	/* Green intensity from 0 to 255 controls the green emitter. */
	uint8_t green;
	/* Red intensity from 0 to 255 controls the red emitter. */
	uint8_t red;
	/* Blue intensity from 0 to 255 controls the blue emitter. */
	uint8_t blue;
} pixel_t;

/* Before filling a uniform frame, pass colour by value with channels 0–255, count lit pixels (1–60), channel_ma milliamps per full emitter and budget_ma total milliamps (both 1–65535). Returns the uniformly scaled colour within budget, rounded down. Pure arithmetic, safe across tasks. */
pixel_t pixel_limit_current(pixel_t colour, unsigned count, uint16_t channel_ma, uint16_t budget_ma);
