#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Keep the original 50 ms stability window on both edges to filter chatter. */
enum { STABLE_US = 50000 };

typedef struct {
    /* Latest contact level, used to detect a change during the window. */
    bool candidate;
    /* Accepted contact level, used to suppress repeats while held. */
    bool pressed;
    /* Monotonic microseconds at the last change, independent of tick rollover. */
    int64_t changed_at;
} debounce_t;

/* Filter one raw contact sample without blocking the display task. Zero state
   once and reuse it for the same controller. Pass contact as the current down
   level and now as monotonic microseconds. Restart the stability window on
   each change. Return true only when a new level persists for 50 ms and copy
   that level to state->pressed so the caller can distinguish both edges. */
static inline bool debounce_edge(debounce_t *state, bool contact, int64_t now)
{
    /* Restart the window whenever the raw level changes. */
    if (contact != state->candidate) {
        state->candidate = contact;
        state->changed_at = now;
    }
    /* Suppress repeated levels and changes shorter than the stability window. */
    if (contact == state->pressed || now - state->changed_at < STABLE_US) {
        return false;
    }
    state->pressed = contact;
    return true;
}
