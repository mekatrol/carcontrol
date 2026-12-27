#include "menu.h"
#include "palette.h"
#include <stdlib.h>

#ifndef PANEL_SUBMENU_ENABLED
#define PANEL_SUBMENU_ENABLED 1
#endif

enum {
  /* Two seconds distinguish navigation from a short tap. */
  HOLD_MS = 2000,
  /* Allow 350 milliseconds between home taps to distinguish a double tap. */
  DOUBLE_MS = 350,
  /* Twenty seconds of inactivity close either menu. */
  TIMEOUT_MS = 20000,
  /* Four equally spaced controls occupy the dial quadrants. */
  BUTTONS = 4,
  /* A negative index marks a gap so release skips the action. */
  NO_BUTTON = -1,
  /* Zero means the strip is off, leaving positive values for colours. */
  STRIP_OFF = 0,
  /* Offset zero-based button indices to reserve zero for off. */
  COLOUR_OFFSET = 1,
  /* Use zero inset for the full touch area including the border. */
  OUTLINE = 0,

  /* Half dimensions in pixels keep corners inside the charge arc. */
  HALF_WIDTH = 34,
  /* Shorter vertical sides leave space between the two rows. */
  HALF_HEIGHT = 27,
  /* Round each corner by ten pixels for a consistent hit area. */
  RADIUS = 10,
  /* Two pixels outline the inactive controls. */
  BORDER = 2,
  /* Sixteen bitmap cells at two pixels each fit inside the buttons. */
  CELLS = 16,
  /* Start at bit 15 because the left pixel is the most significant bit. */
  FIRST_BIT = CELLS - 1,
  /* Enlarge each icon pixel for readability on the small display. */
  SCALE = 2,
  /* Full scale matches the dashboard percentage range. */
  FULL = 100
};

/* Shared positions let the same button index select an action or colour. */
enum {
  /* Upper left controls the cargo lamp or white strip. */
  TOP_LEFT,
  /* Upper right opens the submenu or selects orange. */
  TOP_RIGHT,
  /* Lower right controls the rack or selects blue. */
  BOTTOM_RIGHT,
  /* Lower left clears all lights or selects red. */
  BOTTOM_LEFT
};

/* Place centers 48 pixels from each axis to fit the circular border.
   Order clockwise from upper left so both pages share the same geometry. */
static const int centers[BUTTONS][2] = {
    {72, 72}, {168, 72}, {168, 168}, {72, 168}};

/* Test a pixel at offsets x and y from the button center. Use inset in
   pixels from zero through the corner radius to select the outer shape or
   inner fill. Return true on or inside the boundary. Measuring distance to
   the nearest corner center keeps touch targets aligned with painted edges. */
static bool inside(int x, int y, int inset) {
  /* Measure only the distance beyond the straight edges so the
     remaining coordinates describe a circle around each corner. */
  int dx = abs(x) - (HALF_WIDTH - RADIUS);
  int dy = abs(y) - (HALF_HEIGHT - RADIUS);
  int radius = RADIUS - inset;
  /* Clamp the interior to zero so straight edges stay rectangular. */
  if (dx < 0) {
    dx = 0;
  }
  if (dy < 0) {
    dy = 0;
  }
  /* Compare squared distances to avoid a square root per pixel. */
  return dx * dx + dy * dy <= radius * radius;
}

/* Apply the recorded button in menu after a short tap. The caller must
   supply a valid button on the lights or RGB page. Interpret its position
   on that page to change stored light settings or enter the colour menu.
   Keep timing and contact handling in the caller so each release acts once. */
static void activate(menu_t *menu) {
  /* A second selection of the same colour clears the strip. */
  if (menu->page == RGB) {
    int colour = menu->button + COLOUR_OFFSET;
    menu->lights.colour = menu->lights.colour == colour ? STRIP_OFF : colour;
    return;
  }
  /* Apply the selected action only after the contact ends. */
  switch (menu->button) {
  case TOP_LEFT:
    menu->lights.cargo = !menu->lights.cargo;
    break;
  case TOP_RIGHT:
    menu->page = RGB;
    break;
  case BOTTOM_RIGHT:
    menu->lights.rack = !menu->lights.rack;
    break;
  case BOTTOM_LEFT:
    menu->lights = (lights_t){0};
    break;
  }
}

/* Advance the persistent menu using now in monotonic milliseconds. Pass
   a stable event or NULL to check timers alone. Resolve inactivity and holds
   before release handling so a late release cannot trigger a tap. Record the
   press target because release coordinates may be absent. Update navigation,
   timing and stored light settings in place, consuming opening and hold
   contacts. */
void menu_update(menu_t *menu, const touch_event_t *event, int64_t now) {
  /* Keep diagnostics open until a fresh press. Consume it here so its
     release cannot start a new home gesture or operate a light. */
  if (menu->page == DEBUG) {
    if (event && event->pressed) {
      menu->page = HOME;
      menu->activity = now;
    }
    return;
  }
  /* Resolve the first tap before processing a later, independent contact. */
  if (menu->pending && now - menu->activity >= DOUBLE_MS) {
    menu->pending = false;
    menu->page = LIGHTS;
    menu->activity = now;
  }
  /* Expire idle menus before interpreting a new press on the home screen. */
  if (!menu->armed && now - menu->activity >= TIMEOUT_MS) {
    menu->page = HOME;
  }
  /* Consume a long contact even if the first timer check sees its release. */
  if (menu->armed && now - menu->pressed_at >= HOLD_MS) {
    menu->page = menu->page == RGB ? LIGHTS : HOME;
    menu->armed = false;
    menu->activity = now;
  }
  /* Timer checks have no contact to dispatch. */
  if (!event) {
    return;
  }
  /* Refresh the countdown on both edges, including touches in the gaps. */
  menu->activity = now;
  /* Disarm every release to prevent a second action from the same tap. */
  if (!event->pressed) {
    if (menu->armed && menu->button != NO_BUTTON) {
      activate(menu);
    }
    menu->armed = false;
    return;
  }
  /* Leave the opening contact unarmed so its release cannot select a light. */
  if (menu->page == HOME) {
#if PANEL_SUBMENU_ENABLED
    if (menu->pending) {
      menu->page = DEBUG;
      menu->pending = false;
    } else {
      menu->pending = true;
    }
#endif
    return;
  }
  /* Arm holds anywhere and remember a button only inside its outline. */
  menu->armed = true;
  menu->pressed_at = now;
  menu->button = NO_BUTTON;
  for (int i = 0; i < BUTTONS; i++) {
    if (inside(event->x - centers[i][0], event->y - centers[i][1], OUTLINE)) {
      menu->button = i;
    }
  }
}

/* Calculate the remaining dial fill after updating an open menu at the
   same monotonic millisecond time now. Return 100 during an armed contact.
   Otherwise subtract the elapsed fraction of 20 seconds using integer
   arithmetic so the dial stays visible until the timeout closes the menu. */
int menu_percent(const menu_t *menu, int64_t now) {
  /* Keep the dial full during contact and count down after release. */
  return menu->armed ? FULL : FULL - (now - menu->activity) * FULL / TIMEOUT_MS;
}

/* Each hexadecimal row encodes sixteen pixels from left to right.
   The bulb, LED strip, rack with side beams and power symbol identify actions.
 */
static const uint16_t icons[BUTTONS][CELLS] = {
    {0x03c0, 0x0c30, 0x1008, 0x2004, 0x2004, 0x2004, 0x1008, 0x1008, 0x0810,
     0x0420, 0x0420, 0x07e0, 0, 0x07e0, 0, 0x03c0},
    {0, 0, 0, 0xffff, 0x8001, 0xb66d, 0xb66d, 0x8001, 0xb66d, 0xb66d, 0x8001,
     0xffff},
    {0, 0x3ffc, 0x2004, 0x3ffc, 0, 0x1ff8, 0x1008, 0x2004, 0x7ffe, 0x4182,
     0x5ffa, 0x4002, 0x7ffe, 0x300c, 0x300c},
    {0x0180, 0x0180, 0x0990, 0x1998, 0x318c, 0x2184, 0x6186, 0x6186, 0x6006,
     0x6006, 0x300c, 0x300c, 0x1818, 0x0c30, 0x07e0, 0}};

/* Paint the visible menu over the prepared background at pixel row y
   (0 through 239). Write only the button areas of the 240-word RGB565 row
   so the dial remains intact. Use the same rounded geometry as hit testing
   and the stored light state to invert selected controls. Scale the icon
   bitmaps or draw colour samples without changing menu state. */
void menu_row(const menu_t *menu, int y, uint16_t *row) {
  /* RGB565 swatches identify the four choices even when selected. */
  /* All channels at maximum make the outline visible on black. */
  const uint16_t white = 0xffff;
  /* Zero intensity matches the unused screen area. */
  const uint16_t black = 0;
  /* Match the clockwise layout with white, orange, blue and red
     samples so users can identify each choice without text. */
  /* RGB565 orange matches the warm strip setting. */
  const uint16_t orange = 0xfd20;
  /* RGB565 pure red identifies the red strip setting. */
  const uint16_t red = 0xf800;
  const uint16_t colours[] = {white, orange, PANEL_BLUE, red};
  /* Half the scaled width in pixels centers the square icon. */
  const int extent = CELLS * SCALE / 2;
  for (int i = 0; i < BUTTONS; i++) {
    /* Skip controls outside the current DMA row. */
    int dy = y - centers[i][1];
    if (abs(dy) > HALF_HEIGHT) {
      continue;
    }
    /* Align light settings with the button order to highlight the
       submenu entry whenever any strip colour is active. */
    bool active[] = {menu->lights.cargo, menu->lights.colour != STRIP_OFF,
                     menu->lights.rack, false};
    bool selected = menu->page == RGB ? menu->lights.colour == i + COLOUR_OFFSET
                                      : active[i];
    for (int dx = -HALF_WIDTH; dx <= HALF_WIDTH; dx++) {
      /* Preserve the dial background outside the rounded corners. */
      if (!inside(dx, dy, OUTLINE)) {
        continue;
      }
      /* Invert the fill and icon together to preserve contrast. */
      uint16_t pixel = selected || !inside(dx, dy, BORDER) ? white : black;
      if (dx >= -extent && dx < extent && dy >= -extent && dy < extent) {
        /* Convert panel pixels to bitmap cells for nearest-neighbour scaling.
         */
        int column = (dx + extent) / SCALE;
        int line = (dy + extent) / SCALE;
        if (menu->page == RGB) {
          /* Outline the white swatch on a white selected background. */
          pixel =
              selected && i == TOP_LEFT &&
                      (abs(dx) >= extent - BORDER || abs(dy) >= extent - BORDER)
                  ? black
                  : colours[i];
        } else if (icons[i][line] & (1U << (FIRST_BIT - column))) {
          pixel = selected ? black : white;
        }
      }
      row[centers[i][0] + dx] = pixel;
    }
  }
}
