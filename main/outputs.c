#include "board_s3.h"
#include "driver/gpio.h"
#include "driver/rmt_tx.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "switches.h"
#include <stdint.h>
#include <stdlib.h>

enum {
	/* Low turns an active-high driver off while the switches settle. */
	OFF = 0,
	/* High enables the external driver while its switch is closed. */
	ON = 1,
	/* Three bytes carry green, red and blue intensity for one pixel. */
	COMPONENTS = 3,
	/* Each colour byte reaches full intensity at 255 for switch 1 white. */
	FULL = 255,
	/* Round half of 255 upward to 128 for switch 2 red. */
	HALF = 128,
	/* Zero intensity on all three components extinguishes the strip. */
	BLACK = 0,
	/* Budget 3000 milliamps for the whole strip so white stays within the
	   specified supply limit. */
	STRIP_CURRENT_MA = 3000,
	/* Estimate 20 milliamps per fully lit emitter because each pixel has
	   independent red, green and blue channels. */
	CHANNEL_CURRENT_MA = 20,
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
	/* Reserve 1536 pulse pairs in DMA memory to fit 60 pixels at 24 bits
	   each plus the end marker without refilling during transmission. */
	SYMBOLS = 1536,
	/* One pending frame suffices because the worker waits before reuse. */
	QUEUE_DEPTH = 1,
	/* Allow 100 ms for a frame that takes under 10 ms at maximum length. */
	FRAME_TIMEOUT_MS = 100,
	/* Two ticks guarantee at least one full tick low for the 280 µs latch. */
	POLL_TICKS = 2,
	/* Reserve 4096 bytes for driver setup and transmission calls. */
	STACK_BYTES = 4096,
	/* Match the sampler's priority so display traffic cannot delay switching. */
	PRIORITY = 2,
};

/* Store intensities in wire order so each byte reaches the intended emitter. */
typedef struct {
	/* Green intensity from 0 to 255 goes first because the strip reads green
	 * first. */
	uint8_t green;
	/* Red intensity from 0 to 255 follows green to address the red emitter. */
	uint8_t red;
	/* Blue intensity from 0 to 255 completes the pixel before the next green
	 * byte. */
	uint8_t blue;
} pixel_t;

/* Limit a uniform frame after switch selection and before copying pixels.
   Pass colour by value with each channel initialized to 0 through 255.
   Return the scaled pixel synchronously without changing shared state.
   The configured strip length is 1 through 60 pixels. */
static pixel_t limit_current(pixel_t colour) {
	/* Sum the channel levels because each emitter contributes independently
	   to the estimated current. Black needs no scaling and would divide by zero. */
	const uint32_t rgb_sum = (uint32_t)colour.red + colour.green + colour.blue;
	if (rgb_sum == BLACK) {
		return colour;
	}

	/* Use 64-bit products to preserve the budget before division. One FULL
	   converts channel levels to fractions of maximum current. The second
	   expresses the allowed brightness on the same byte scale. Round down
	   so the estimated strip current stays within the budget. */
	const uint64_t denominator =
	    (uint64_t)CONFIG_CAR_OUTPUT_1_LEDS * CHANNEL_CURRENT_MA * rgb_sum;

	const uint64_t intensity = (uint64_t)STRIP_CURRENT_MA * FULL * FULL / denominator;

	if (intensity >= FULL) {
		return colour;
	}

	/* Apply the same fraction to every channel to preserve the colour as
	   closely as whole byte levels allow. */
	colour.red   = (uint16_t)colour.red * intensity / FULL;
	colour.green = (uint16_t)colour.green * intensity / FULL;
	colour.blue  = (uint16_t)colour.blue * intensity / FULL;
	return colour;
}

/* Own output 1 for the application lifetime. FreeRTOS passes unused as NULL.
   Clear retained pixels at boot and follow stable closures. Wait up to
   100 ms per transfer before reusing the frame. Abort on driver errors
   because the strip could retain a stale colour. This task never returns. */
static void drive(void *unused) {
	(void)unused;
	/* Reserve one entry per configured pixel so the entire strip updates together. */
	static pixel_t frame[CONFIG_CAR_OUTPUT_1_LEDS];
	static_assert(sizeof(pixel_t) == COMPONENTS, "WS2812B pixels must be packed");

	/* Keep the two switch colours independent so each can be tuned separately. */
	const pixel_t               white    = { FULL, FULL, FULL };
	const pixel_t               red_half = { BLACK, HALF, BLACK };
	const pixel_t               red_full = { BLACK, FULL, BLACK };
	const pixel_t               dark     = { BLACK, BLACK, BLACK };
	rmt_encoder_handle_t        encoder  = NULL;
	rmt_channel_handle_t        channel;
	const rmt_transmit_config_t transmit = { 0 };

	/* Start low so the strip sees an idle line before transmission. */
	ESP_ERROR_CHECK(gpio_set_level(IO_OUTPUT_1, OFF));
	ESP_ERROR_CHECK(gpio_set_direction(IO_OUTPUT_1, GPIO_MODE_OUTPUT));

	/* Translate each byte most significant bit first into timed high and
	   low intervals so the hardware maintains timing during task switches. */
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
	ESP_ERROR_CHECK(rmt_new_bytes_encoder(&format, &encoder));

	/* Dedicate one transmitter to GPIO17 so timing stays independent of CPU load. */
	const rmt_tx_channel_config_t config = {
		.gpio_num          = IO_OUTPUT_1,
		.clk_src           = RMT_CLK_SRC_DEFAULT,
		.resolution_hz     = CLOCK_HZ,
		.mem_block_symbols = SYMBOLS,
		.flags.with_dma    = true,
		.trans_queue_depth = QUEUE_DEPTH
	};
	ESP_ERROR_CHECK(rmt_new_tx_channel(&config, &channel));
	ESP_ERROR_CHECK(rmt_enable(channel));

	/* Clear retained colours immediately because the strip can stay powered
	   across a controller reboot. */
	bool initial = true;
	for (;;) {
		/* Keep sending black until both inputs have qualified. */
		unsigned mask = OFF;
		if (!initial) {
			switches_read(&mask);
		}

		pixel_t colour = dark;
		/* With red selected, switch 1 raises its intensity instead of
		   adding green and blue so both red settings stay available. */
		if (mask & SWITCH_RED) {
			colour = (mask & SWITCH_WHITE) ? red_full : red_half;
		} else if (mask & SWITCH_WHITE) {
			colour = white;
		}

		/* Limit the selected colour once because every pixel shares it and
		   the switch settings already encode the requested brightness. */
		colour = limit_current(colour);

		/* Repeat the colour because each pixel consumes its own three bytes. */
		for (unsigned pixel = 0; pixel < CONFIG_CAR_OUTPUT_1_LEDS; ++pixel) {
			frame[pixel] = colour;
		}
		/* Resend every state, including black, so a corrupted frame is
		   replaced even when neither switch changes. */
		ESP_ERROR_CHECK(rmt_transmit(channel, encoder, frame, sizeof(frame), &transmit));
		/* Wait for the final bit before reusing the frame or timing the latch. */
		ESP_ERROR_CHECK(rmt_tx_wait_all_done(channel, FRAME_TIMEOUT_MS));

		/* Hold the line low so pixels latch this frame before the next one. */
		initial = false;
		vTaskDelay(POLL_TICKS);
	}
}

/* Launch the sole output owner once during boot. Return after task creation
   without waiting for hardware setup. Abort if the scheduler cannot allocate
   the worker because no other task can update the pins. */
void outputs_start(void) {
	/* Identify the task in scheduler diagnostics to trace output delays. */
	static const char name[] = "outputs";
	if (xTaskCreate(drive, name, STACK_BYTES, NULL, PRIORITY, NULL) != pdPASS) {
		abort();
	}
}
