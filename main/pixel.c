#include "pixel.h"

/* Limit a uniform frame before copying pixels. Pass colour by value with each channel initialized to 0 through 255. Return the scaled pixel synchronously without changing shared state. Use count (1–60 pixels), channel_ma per emitter and budget_ma total (both 1–65535 milliamps) to estimate the load. */
pixel_t pixel_limit_current(pixel_t colour, unsigned count, uint16_t channel_ma, uint16_t budget_ma) {
	/* Sum the channel levels because each emitter contributes independently to the estimated current. Black needs no scaling and would divide by zero. */
	const uint32_t rgb_sum = (uint32_t)colour.red + colour.green + colour.blue;
	if (rgb_sum == BLACK) {
		return colour;
	}

	/* Use 64-bit products to preserve the budget before division. One FULL converts channel levels to fractions of maximum current. The second expresses the allowed brightness on the same byte scale. Round down so the estimated strip current stays within the budget. */
	const uint64_t denominator = (uint64_t)count * channel_ma * rgb_sum;

	const uint64_t intensity = (uint64_t)budget_ma * FULL * FULL / denominator;

	if (intensity >= FULL) {
		return colour;
	}

	/* Apply the same fraction to every channel to preserve the colour as closely as whole byte levels allow. */
	colour.red   = (uint16_t)colour.red * intensity / FULL;
	colour.green = (uint16_t)colour.green * intensity / FULL;
	colour.blue  = (uint16_t)colour.blue * intensity / FULL;
	return colour;
}
