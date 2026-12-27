#pragma once
#include <stdint.h>

typedef struct {
    /* Three null-terminated readings in percent, amperes and volts order.
       Sixteen bytes per label allow a sign, decimal digits and unit. */
    char labels[3][16];
    /* Clockwise endpoint in whole degrees from the bottom of the screen. */
    int endpoint;
    /* RGB565 fill selected from the unrounded charge percentage. */
    uint16_t color;
} dashboard_t;

void dashboard_prepare(dashboard_t *screen, float charge, float amps, float volts);
void dashboard_row(const dashboard_t *screen, int y, uint16_t *row);
