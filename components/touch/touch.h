#pragma once
#include <stdbool.h>

/* Initialize the single touch controller before the first wait. Pass GPIO
   numbers for sda (data), scl (clock), reset (active low) and irq (report
   signal). Configure the bus, wait for reset and boot, then create the wake
   semaphore before enabling interrupts so the handler always has a target.
   Setup failures abort startup because subsequent reads require all resources. */
void touch_start(int sda, int scl, int reset, int irq);

/* A stable edge carries the contact level and panel coordinates in pixels. */
typedef struct {
    /* True on press and false on release so a tap can fire once. */
    bool pressed;
    /* Horizontal pixel from the left edge for button selection. */
    int x;
    /* Vertical pixel from the top edge for button selection. */
    int y;
} touch_event_t;

/* Wait for a stable edge on the initialized controller. Use timeout_ms as
   the frame budget in milliseconds and event as writable output. Sleep on
   the interrupt while idle and poll during contact to detect silent releases.
   Ignore failed reads to avoid inventing edges. Return true after writing
   the level and pixel coordinates, or false with event untouched when the
   wait expires. A bus transfer already in progress can extend the wait. */
bool touch_wait(int timeout_ms, touch_event_t *event);
