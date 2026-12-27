#pragma once
#include <stdbool.h>

/* Run the visual checks on the calling task so only one writer owns the bus. */
void panel_test(int light, int dc, int cs, int clock, int data, int reset, bool (*wait_frame)(int));
