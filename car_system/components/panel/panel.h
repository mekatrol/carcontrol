#pragma once
#include "vedirect.h"
/* Allocate the latest-sample queue once before starting UART so the first
   reading can be received even while the panel is initializing. */
void panel_init_readings(void);
/* Replace the queued sample from the UART task without waiting for a redraw
   so the display can read a consistent set of measurements independently. */
void panel_publish(ve_sample_t sample);
#include <stdbool.h>

/* Draw demo frames until a valid reading arrives, then redraw the latest sample on the calling task so only one writer owns the bus. */
void panel_test(int light, int dc, int cs, int clock, int data, int reset, bool (*wait_frame)(int));
