#pragma once
#include <stdbool.h>

/* Call once per exclusive board GPIO pin from the worker before updates. Start low to keep the load off. Returns after setup or aborts on GPIO errors. */
void on_off_init(int pin);

/* After setup, set the same pin high when enabled is true and low otherwise. Returns immediately after writing the level or aborts on GPIO errors. */
void on_off_set(int pin, bool enabled);
