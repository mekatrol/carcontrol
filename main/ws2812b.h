#pragma once
#include "pixel.h"
#include "driver/rmt_tx.h"

typedef struct {
	/* Encoder allocated once per strip so simultaneous channels own separate state. */
	rmt_encoder_handle_t encoder;
	/* Enabled transmitter for the assigned pin, retained for the worker lifetime. */
	rmt_channel_handle_t channel;
} ws2812b_t;

/* Initialize writable strip storage once for an exclusive board GPIO pin. The worker retains it for life. Returns with the line low or aborts on failure. */
void ws2812b_init(ws2812b_t *strip, int pin);

/* Send colour (0–255 per channel) to count pixels (1–60) on the initialized worker-owned strip. Wait up to 100 ms for completion or abort on failure. Allow two ticks before the next frame so the LEDs latch the data. */
void ws2812b_send(ws2812b_t *strip, unsigned count, pixel_t colour);
