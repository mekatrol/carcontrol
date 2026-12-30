#pragma once
#include "menu.h"

typedef struct {
	/* Three null-terminated readings in percent, amperes and volts order.
	   Sixteen bytes per label allow a sign, decimal digits and unit. */
	char labels[3][16];
	/* Signed amperes before rounding preserve direction for the status label. */
	float amps;
	/* Clockwise endpoint in whole degrees from the bottom of the screen. */
	int endpoint;
	/* Remaining idle time as a percentage of the lower arc. */
	int idle_percent;
	/* True when the last valid report has expired, selecting red labels
	   and a warning triangle on the home screen. */
	bool stale;
	/* RGB565 fill selected from the unrounded charge percentage. */
	uint16_t color;
} dashboard_t;

/* Convert percent in the range 0 through 100 to a whole-degree endpoint
   in screen. Scale from the first tick rather than zero so charge and time
   share the same sweep. Preserve the labels and colour when changing the arc. */
void dashboard_set_percent(dashboard_t *screen, int percent);
/* Prepare screen once per frame so the row renderer can reuse the same
   text and dial settings. Format charge in percent, signed amps in amperes
   and volts in volts. Clamp and truncate charge for the arc while using the
   original value for colour thresholds and the decimal label. Clear stale so the caller can flag expired data. */
void dashboard_prepare(dashboard_t *screen, float charge, float amps, float volts);
/* Build one complete scan line from the prepared screen and current menu.
   Pass y from 0 through 239 and a writable row of 240 native RGB565 words.
   Clear the row and calculate angles only within the dial band to limit work.
   Overlay either menu controls or scaled text so the caller can transmit
   each line immediately without storing the entire frame. */
void dashboard_row(const dashboard_t *screen, const menu_t *menu, int y, uint16_t *row);
