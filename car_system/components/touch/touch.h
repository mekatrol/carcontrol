#pragma once
#include <stdbool.h>

/* Set up the single onboard controller before the display starts waiting. */
void touch_start(int sda, int scl, int reset, int irq);

/* Return true once per stable press, or false when the frame deadline expires. */
bool touch_wait(int timeout_ms);
