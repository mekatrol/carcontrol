#include "ws2812b.h"
#include <stdlib.h>

#include "driver/gpio.h"
#include "driver/rmt_tx.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


enum {
	/* Low holds the data line idle between frames. */
	OFF = 0,
	/* High starts each encoded bit. */
	ON = 1,
	/* Three bytes carry green, red and blue intensity for one pixel. */
	COMPONENTS = 3,
	/* Support up to 60 pixels so a complete frame fits the DMA reservation. */
	MAX_PIXELS = 60,
	/* Ten million ticks per second give 100 ns pulse resolution. */
	CLOCK_HZ = 10000000,
	/* Four ticks high distinguish a zero bit from a one bit. */
	ZERO_HIGH = 4,
	/* Eight ticks low complete the 1.2 microsecond zero bit. */
	ZERO_LOW = 8,
	/* Eight ticks high tell the pixel to store a one bit. */
	ONE_HIGH = 8,
	/* Four ticks low complete the 1.2 microsecond one bit. */
	ONE_LOW = 4,
	/* Reserve 1536 pulse pairs in DMA memory to fit 60 pixels at 24 bits each plus the end marker without refilling during transmission. */
	SYMBOLS = 1536,
	/* One pending frame suffices because the worker waits before reuse. */
	QUEUE_DEPTH = 1,
	/* Allow 100 ms for a frame that takes under 10 ms at maximum length. */
	FRAME_TIMEOUT_MS = 100,
};

/* Initialize the worker's persistent strip state once for its exclusive board GPIO pin before sending. Return with the transmitter enabled or abort on errors because the line could otherwise retain stale data. */
void ws2812b_init(ws2812b_t *strip, int pin) {
	/* Start low so the strip sees an idle line before transmission. */
	ESP_ERROR_CHECK(gpio_set_level(pin, OFF));
	ESP_ERROR_CHECK(gpio_set_direction(pin, GPIO_MODE_OUTPUT));

	/* Translate each byte most significant bit first into timed high and low intervals so the hardware maintains timing during task switches. */
	const rmt_bytes_encoder_config_t format = {
		.bit0            = { .level0    = ON,
		                     .duration0 = ZERO_HIGH,
		                     .level1    = OFF,
		                     .duration1 = ZERO_LOW },
		.bit1            = { .level0    = ON,
		                     .duration0 = ONE_HIGH,
		                     .level1    = OFF,
		                     .duration1 = ONE_LOW },
		.flags.msb_first = true
	};
	ESP_ERROR_CHECK(rmt_new_bytes_encoder(&format, &strip->encoder));

	/* Dedicate one transmitter to the assigned pin so timing stays independent of CPU load. */
	const rmt_tx_channel_config_t config = {
		.gpio_num          = pin,
		.clk_src           = RMT_CLK_SRC_DEFAULT,
		.resolution_hz     = CLOCK_HZ,
		.mem_block_symbols = SYMBOLS,
		.flags.with_dma    = true,
		.trans_queue_depth = QUEUE_DEPTH
	};
	ESP_ERROR_CHECK(rmt_new_tx_channel(&config, &strip->channel));
	ESP_ERROR_CHECK(rmt_enable(strip->channel));
}

/* Send colour by value (0–255 per emitter) to count pixels (1–60) using the initialized worker-owned strip. Wait up to 100 ms before releasing the frame or abort on errors to prevent reuse during transmission. */
void ws2812b_send(ws2812b_t *strip, unsigned count, pixel_t colour) {
	/* Reject invalid lengths before writing so a bad profile cannot overflow the frame or request an empty transmission. */
	if (!count || count > MAX_PIXELS) {
		abort();
	}

	/* Bound the shared frame because the worker completes each send before reuse. */
	static pixel_t frame[MAX_PIXELS];
	static_assert(sizeof(pixel_t) == COMPONENTS, "WS2812B pixels must be packed");

	/* Use default transfer flags so the line returns low after each frame. */
	const rmt_transmit_config_t transmit = { 0 };

	/* Repeat the colour because each pixel consumes its own three bytes. */
	for (unsigned pixel = 0; pixel < count; ++pixel) {
		frame[pixel] = colour;
	}
	/* Resend every state, including black, so a corrupted frame is replaced even when neither switch changes. */
	ESP_ERROR_CHECK(rmt_transmit(strip->channel, strip->encoder, frame, count * sizeof(pixel_t), &transmit));
	/* Wait for the final bit before reusing the frame or timing the latch. */
	ESP_ERROR_CHECK(rmt_tx_wait_all_done(strip->channel, FRAME_TIMEOUT_MS));
}
