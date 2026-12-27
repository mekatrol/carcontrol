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

static inline bool debounce_press(debounce_t *state, bool contact, int64_t now)
{
    /* Restart the window whenever the raw level changes. */
    if (contact != state->candidate) {
        state->candidate = contact;
        state->changed_at = now;
    }
    /* Only a stable release can rearm the next press. */
    if (contact == state->pressed || now - state->changed_at < STABLE_US) {
        return false;
    }
    state->pressed = contact;
    return contact;
}
