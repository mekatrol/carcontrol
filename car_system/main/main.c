#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

enum {
    /* Wait 1000 milliseconds between messages so the monitor shows one
       easily readable update per second. */
    HEARTBEAT_INTERVAL_MS = 1000,
};

/* Include the compiled chip name and a counter so the operator can verify
   the selected target and distinguish a running board from repeated resets. */
static const char heartbeat_format[] = "car_system %s heartbeat %u\n";

void app_main(void)
{
    /* Start at zero on each boot so a restart is visible on the console. */
    unsigned int count = 0;
    for (;;) {
        /* Print immediately so the first message confirms startup. */
        printf(heartbeat_format, CONFIG_IDF_TARGET, count++);

        /* Convert milliseconds to scheduler ticks and yield the processor
           so the idle task can run between messages. */
        vTaskDelay(pdMS_TO_TICKS(HEARTBEAT_INTERVAL_MS));
    }
}
