#pragma once
#include "touch.h"
#include <stdint.h>

typedef enum {
    /* Status screen displays the battery readings. */
    HOME,
    /* Main controls operate the cargo and rack lights. */
    LIGHTS,
    /* Colour controls select one strip colour at a time. */
    RGB,
    /* Live switch diagnostics return directly to the dashboard. */
    DEBUG
} page_t;

typedef struct {
    /* Cargo lamp and paired rack lamps retain their independent settings. */
    bool cargo;
    /* Both rack lamps share a single switch. */
    bool rack;
    /* Zero disables the strip, otherwise the value identifies its colour. */
    int colour;
} lights_t;

typedef struct {
    /* Current page determines the controls and navigation destination. */
    page_t page;
    /* Pending first home tap allows a second contact to select diagnostics. */
    bool pending;
    /* Stable closure bits for A, B, C and D, valid only when ready. */
    unsigned contacts;
    /* Latest GPIO15 and GPIO16 millivolts in header order, negative until the converter responds. */
    int mv[2];
    /* Prevent startup from being displayed as four open contacts. */
    bool ready;
    /* Keep light settings across navigation and inactivity. */
    lights_t lights;
    /* Only a fresh menu press arms a tap or hold. */
    bool armed;
    /* Capture the press target because release reports can omit coordinates. */
    int button;
    /* Start of the armed contact in monotonic milliseconds. */
    int64_t pressed_at;
    /* Last entry or interaction in monotonic milliseconds. */
    int64_t activity;
} menu_t;

/* Update the caller's menu in place. Initialize it to zero once at startup
   so the display starts at home with all lights off. Pass a debounced press
   or release in event, or NULL on a timer tick so holds and inactivity can
   trigger navigation even when the touch level stays unchanged.

   Pass the current time in now, using the same monotonic clock in milliseconds.
   A home tap schedules Lights unless another tap selects Debug. A short
   menu tap activates the button under the press on release, since release
   coordinates may be missing. A two-second hold goes back one level once.
   Each edge resets inactivity. Lights and RGB return home after 20 idle seconds.
   Debug stays open until the next press returns home. Navigation preserves the stored light settings. */
void menu_update(menu_t *menu, const touch_event_t *event, int64_t now);

/* Return the whole percentage of inactivity time remaining for the dial.
   Call after menu_update with the same monotonic millisecond timestamp now
   while Lights or RGB is visible, so an expired menu has already returned home.
   An armed contact keeps the dial at 100 percent. Otherwise the percentage
   falls from 100 to 1 as the 20-second interval elapses. */
int menu_percent(const menu_t *menu, int64_t now);

/* Overlay the visible lights or RGB menu on one prepared display row.
   Pass y as the pixel index from the top (0 through 239) and row as a
   writable array of 240 RGB565 pixels in native byte order, left to right.
   Draw the background and countdown arc first because this function writes
   only the button areas. It uses the stored light settings to invert active
   buttons and leaves the menu state and surrounding pixels untouched. */
void menu_row(const menu_t *menu, int y, uint16_t *row);
