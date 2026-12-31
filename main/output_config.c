#include "output_config.h"
#include "board_s3.h"
#include "sdkconfig.h"

enum {
	/* Allow 3000 milliamps for the installed strip to protect its supply. */
	STRIP_CURRENT_MA = 3000,
	/* Estimate 20 milliamps per fully lit emitter for the installed LEDs. */
	CHANNEL_CURRENT_MA = 20,
};

/* Describe the installed wiring and switch assignments together so changing a pin or load requires only a profile change. Unspecified states default to zero intensity so open inputs clear retained colours at boot. */
const output_config_t output_profile[] = {
	{
	    .pin            = IO_OUTPUT_1,
	    .type           = OUTPUT_WS2812B,
	    .settings.strip = {
	        .count      = CONFIG_CAR_OUTPUT_1_LEDS,
	        .channel_ma = CHANNEL_CURRENT_MA,
	        .budget_ma  = STRIP_CURRENT_MA,
	        .colours    = {
                [SWITCH_WHITE]  = { FULL, FULL, FULL },
                [SWITCH_RED]    = { BLACK, HALF, BLACK },
                [SWITCH_WHITE |
                    SWITCH_RED] = { BLACK, FULL, BLACK },
            },
	    },
	},
};

/* Derive the entry count so adding a pin automatically includes it in dispatch. */
const size_t output_count = sizeof(output_profile) / sizeof(output_profile[0]);
