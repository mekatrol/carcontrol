#include "palette.h"
#include "dashboard.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

enum {
	/* The original dial centers both axes at pixel 120 on a 240-pixel panel. */
	CENTER = 120,
	/* A full revolution spans 360 degrees so negative angles wrap clockwise. */
	FULL_TURN = 360,
	/* A half revolution spans 180 degrees per pi radians for atan2f conversion. */
	HALF_TURN = FULL_TURN / 2,
	/* The outer edge leaves two pixels at the rim for the round bezel. */
	OUTER = 118,
	/* The inner edge leaves a ten-pixel band for the capacity indicator. */
	INNER = 108,
	/* Start 30 degrees clockwise from bottom to leave room below the labels. */
	START = 30,
	/* Stop at 330 degrees to mirror the start across the vertical axis. */
	END = 330,
	/* Extend each tick one degree either side of its endpoint for visibility. */
	TICK = 1,
	/* The original scale spans 100 percentage points for a full battery. */
	FULL = 100,
	/* Below 30 percent the original display indicates low charge. */
	LOW = 30,
	/* From 60 percent the original display indicates high charge. */
	HIGH = 60,
	/* RGB565 red highlights low charge. */
	RED = 0xf800,
	/* RGB565 green uses all 63 green levels and zero red and blue so
	   charging stands out against the black screen. */
	CHARGING_GREEN = 0x07e0,
	/* RGB565 orange marks the middle charge range. */
	ORANGE = 0xfda0,
	/* RGB565 green-yellow marks the upper charge range. */
	GREEN_YELLOW = 0xb7e0,
	/* RGB565 dark grey keeps both endpoints visible at zero charge. */
	GREY = 0x7bef,
	/* RGB565 white gives all readings maximum contrast. */
	WHITE = 0xffff,
	/* RGB565 black clears unused pixels and the unfilled arc. */
	BLACK = 0,
	/* Five bitmap columns fit the original six-column character pitch. */
	WIDTH = 5,
	/* Seven bitmap rows leave one blank row in the original eight-row cell. */
	HEIGHT = 7,
	/* One blank column separates adjacent glyphs at every scale. */
	PITCH = WIDTH + 1,
};

/* Each column uses its lowest bit for the top pixel so the original
   five-column digits and units can be enlarged without a font library. */
static const uint8_t glyphs[][WIDTH] = {
	{ 0x3e, 0x51, 0x49, 0x45, 0x3e },
	{ 0, 0x42, 0x7f, 0x40, 0 },
	{ 0x42, 0x61, 0x51, 0x49, 0x46 },
	{ 0x21, 0x41, 0x45, 0x4b, 0x31 },
	{ 0x18, 0x14, 0x12, 0x7f, 0x10 },
	{ 0x27, 0x45, 0x45, 0x45, 0x39 },
	{ 0x3c, 0x4a, 0x49, 0x49, 0x30 },
	{ 1, 0x71, 9, 5, 3 },
	{ 0x36, 0x49, 0x49, 0x49, 0x36 },
	{ 6, 0x49, 0x49, 0x29, 0x1e },
	{ 0, 0x60, 0x60, 0, 0 },
	{ 8, 8, 8, 8, 8 },
	{ 0x23, 0x13, 8, 0x64, 0x62 },
	{ 0x7e, 0x11, 0x11, 0x11, 0x7e },
	{ 0x1f, 0x20, 0x40, 0x20, 0x1f },
	/* Extend the five-column font for pin names, contact states and exit hint. */
	{ 127, 65, 65, 65, 62 },
	{ 127, 73, 73, 73, 54 },
	{ 62, 65, 65, 65, 34 },
	{ 127, 9, 9, 9, 6 },
	{ 0, 65, 127, 65, 0 },
	{ 127, 9, 9, 9, 1 },
	{ 62, 65, 65, 65, 62 },
	{ 127, 2, 4, 8, 127 },
	{ 62, 65, 73, 73, 122 },
	{ 127, 8, 8, 8, 127 },
	{ 127, 64, 64, 64, 64 },
	{ 127, 73, 73, 73, 65 },
	{ 38, 73, 73, 73, 50 },
	{ 127, 2, 12, 2, 127 },
	{ 63, 64, 64, 64, 63 },
	{ 1, 1, 127, 1, 1 },
	{ 127, 9, 25, 41, 70 }, /* R */
	{ 1, 2, 124, 2, 1 }, /* Y */
};
static const char symbols[] = "0123456789.-%AVDBCPIFONGHLESMUTRY";

/* Convert percent in the range 0 through 100 to a whole-degree endpoint
   in screen. Scale from the first tick rather than zero so charge and time
   share the same sweep. Preserve the labels and colour when changing the arc. */
void dashboard_set_percent(dashboard_t *screen, int percent) {
	/* Map the remaining percentage onto the same sweep for both screens. */
	screen->endpoint = START + percent * (END - START) / FULL;
}

/* Prepare screen once per frame so the row renderer can reuse the same
   text and dial settings. Format charge in percent, signed amps in amperes
   and volts in volts. Clamp and truncate charge for the arc while using the
   original value for colour thresholds and the decimal label. */
void dashboard_prepare(dashboard_t *screen, float charge, float amps, float volts) {
	/* Preserve the original decimal precision and unit suffixes so readings
	   round independently of the integer capacity indicator. */
	/* Show tenths of a percent to distinguish readings near charge thresholds. */
	static const char charge_format[] = "%.1f%%";
	/* Show hundredths of an amp so small charging currents remain visible. */
	static const char current_format[] = "%.2fA";
	/* Show hundredths of a volt to distinguish small battery voltage changes. */
	static const char voltage_format[] = "%.2fV";
	snprintf(screen->labels[0], sizeof(screen->labels[0]), charge_format, charge);
	snprintf(screen->labels[1], sizeof(screen->labels[1]), current_format, amps);
	snprintf(screen->labels[2], sizeof(screen->labels[2]), voltage_format, volts);

	/* Limit the sweep to the dial and truncate percent before scaling
	   because the original arc accepts integer charge values. */
	int percent = (int)fminf(FULL, fmaxf(0, charge));
	screen->amps = amps;
	/* Default to normal labels so a fresh report clears an old warning. */
	screen->stale        = false;
	screen->idle_percent = 0;
	dashboard_set_percent(screen, percent);
	screen->color = charge >= HIGH ? GREEN_YELLOW : charge >= LOW ? ORANGE
	                                                              : RED;
}

/* Build one complete scan line from the prepared screen and current menu.
   Pass y from 0 through 239 and a writable row of 240 native RGB565 words.
   Clear the row and calculate angles only within the dial band to limit work.
   Overlay either menu controls or scaled text so the caller can transmit
   each line immediately without storing the entire frame. */
void dashboard_row(const dashboard_t *screen, const menu_t *menu, int y, uint16_t *row) {
	/* Use the original vertical centers in pixels and enlargement factors
	   to keep the smaller charge above the current and voltage readings. */
	static const int centers[] = { 45, 100, 165, 132 };
	static const int scales[]  = { 3, 4, 4, 2 };

	/* Clear the row and evaluate angles only inside the narrow dial band
	   to keep the cost of trigonometry low on the microcontroller. */
	int dy = y - CENTER;
	for (int x = 0; x < CENTER * 2; x++) {
		row[x] = BLACK;
		/* Leave the rim clear during diagnostics because neither timer runs. */
		if (menu->page == DEBUG) {
			continue;
		}
		int dx     = x - CENTER;
		int radius = dx * dx + dy * dy;
		if (radius < INNER * INNER || radius > OUTER * OUTER) {
			continue;
		}
		/* Measure clockwise from bottom and wrap negative angles into
		   the positive sweep so the top of the dial reads 180 degrees. */
		float angle = atan2f(-dx, dy) * (HALF_TURN / (float)M_PI);
		if (angle < 0) {
			angle += FULL_TURN;
		}
		if (angle < START || angle > END) {
			float distance = angle > END ? angle - END : angle + FULL_TURN - END;
			row[x]         = distance * FULL < screen->idle_percent * (FULL_TURN - END + START)
			                     ? PANEL_BLUE
			                     : GREY;
		} else if (fabsf(angle - START) <= TICK || fabsf(angle - END) <= TICK) {
			row[x] = GREY;
		} else if (angle >= START && angle <= screen->endpoint) {
			row[x] = screen->color;
		}
	}

	/* Reuse the charge dial for the menu border and replace the text. */
	if (menu->page == LIGHTS || menu->page == RGB) {
		menu_row(menu, y, row);
		return;
	}

	/* Fit a red warning triangle below the voltage and above the dial.
	   Each row stores the half-width in pixels of the outline and the
	   central exclamation mark so the icon needs no extra framebuffer. */
	if (menu->page == HOME && screen->stale) {
		/* Start at pixel 191 to leave space below the voltage digits. */
		const int top = 191;
		/* Use a 19-pixel height for a readable symbol inside the dial. */
		const int height = 19;
		/* Use two pixels for the sloped edges and base to keep them visible. */
		const int stroke = 2;
		/* End the vertical bar at row 11 to leave a gap above the dot. */
		const int bar_end = 11;
		/* Place the dot at rows 13 and 14 to separate it from the base. */
		const int dot  = 13;
		int       line = y - top;
		if (line >= 0 && line < height) {
			/* Expand one pixel per side per row to form the triangle. */
			for (int offset = -line; offset <= line; offset++) {
				int distance = abs(offset);
				if (distance > line - stroke || line >= height - stroke ||
				    (distance < stroke && (line <= bar_end || (line >= dot && line < dot + stroke)))) {
					row[CENTER + offset] = RED;
				}
			}
		}
	}

	/* Share the dashboard font and clipping so diagnostics fit the round dial. */
	/* Name each status so the text and colour follow the same current
	   direction, with missing or expired readings taking priority. */
	/* Warn that current data is unavailable on the home screen. */
	static const char disconnected[] = "DISCONNECTED";
	/* Identify current entering the battery on the home screen. */
	static const char charging[] = "CHARGING";
	/* Identify current leaving the battery on the home screen. */
	static const char supplying[] = "SUPPLYING";
	/* Identify zero current while connected on the home screen. */
	static const char idle[] = "IDLE";
	const char *status = disconnected;
	uint16_t status_ink = RED;
	/* Only use the signed current while the connection is live so an
	   expired sample cannot indicate active charging or supply. */
	if (!screen->stale) {
		if (screen->amps > 0) {
			status = charging;
			status_ink = CHARGING_GREEN;
		} else if (screen->amps < 0) {
			status = supplying;
			status_ink = PANEL_BLUE;
		} else {
			status = idle;
			status_ink = WHITE;
		}
	}
	const char *labels[] = { screen->labels[0], screen->labels[1], screen->labels[2], status };
	const int  *positions = centers;
	const int  *sizes     = scales;
	size_t      count     = sizeof(centers) / sizeof(centers[0]);
	/* Fit two voltage rows and two contact rows inside the round bezel. */
	static const int debug_y[] = { 39, 75, 101, 129, 155, 201 };
	/* Double the font so both pin numbers and readings remain legible. */
	static const int debug_scale[] = { 2, 2, 2, 2, 2, 2 };
	/* Match the four closure bits in header order to show simultaneous presses. */
	static const unsigned bits[] = { 1, 2, 4, 8 };
	/* Keep pin and millivolt value together to identify each resistor network. */
	static const char *formats[] = { "GPIO15 %d MV", "GPIO16 %d MV" };
	/* Reserve space for both formatted readings throughout this scanline. */
	char        voltage[2][24];
	const char *debug[] = { "DEBUG", "GPIO15 -- MV", "A -- B --",
		                    "GPIO16 -- MV", "C -- D --", "TAP HOME" };
	if (menu->page == DEBUG) {
		/* Show valid readings immediately so wiring can be checked during debounce. */
		for (unsigned pair = 0; pair < 2; ++pair) {
			if (menu->mv[pair] >= 0) {
				snprintf(voltage[pair], sizeof(voltage[pair]), formats[pair], menu->mv[pair]);
				debug[1 + pair * 2] = voltage[pair];
			}
		}
		/* Keep pending markers until both networks have qualified. */
		if (menu->ready) {
			static const char *ab[] = { "A OFF B OFF", "A ON B OFF", "A OFF B ON", "A ON B ON" };
			static const char *cd[] = { "C OFF D OFF", "C ON D OFF", "C OFF D ON", "C ON D ON" };
			debug[2]                = ab[menu->contacts & (bits[0] | bits[1])];
			debug[4]                = cd[(menu->contacts & (bits[2] | bits[3])) >> 2];
		}
		positions = debug_y;
		sizes     = debug_scale;
		count     = sizeof(debug_y) / sizeof(debug_y[0]);
	}
	/* Center each complete cell string and expand its active bitmap row
	   directly into the transfer buffer to avoid a full framebuffer. */
	for (size_t i = 0; i < count; i++) {
		int scale  = sizes[i];
		int offset = y - positions[i] + (HEIGHT + 1) * scale / 2;
		if (offset < 0 || offset >= HEIGHT * scale) {
			continue;
		}
		const char *label = menu->page == DEBUG ? debug[i] : labels[i];
		/* Highlight closed contacts while retaining explicit ON and OFF text. */
		uint16_t ink = screen->stale ? RED : WHITE;
		if (menu->page == DEBUG) {
			ink = strstr(label, "ON") ? GREEN_YELLOW : WHITE;
		} else if (label == status) {
			ink = status_ink;
		}
		int width = (int)strlen(label) * PITCH;
		int left  = CENTER - width * scale / 2;
		for (int x = 0; x < CENTER * 2; x++) {
			int column = (x - left) / scale;
			if (x < left || column >= width || column % PITCH >= WIDTH) {
				continue;
			}
			/* Skip unsupported characters to keep invalid readings from
			   indexing outside the bitmap table. */
			const char *symbol = strchr(symbols, label[column / PITCH]);
			if (symbol && (glyphs[symbol - symbols][column % PITCH] & (1 << (offset / scale)))) {
				row[x] = ink;
			}
		}
	}
}
