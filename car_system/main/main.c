#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#if CONFIG_IDF_TARGET_ESP32S3
#include "panel.h"
#include "touch.h"
#include "board_s3.h"
#else
enum {
    /* Wait 1000 milliseconds between messages so the monitor shows one
       easily readable update per second. */
    HEARTBEAT_INTERVAL_MS = 1000,
};

/* Include the compiled chip name and a counter so the operator can verify
   the selected target and distinguish a running board from repeated resets. */
static const char heartbeat_format[] = "car_system %s heartbeat %u\n";

#endif
/* Start the firmware once on the ESP-IDF application task. The selected chip
   determines whether this task owns the display or emits a serial heartbeat.
   On the S3, prepare shared storage before starting the serial reader so an
   early sample survives display setup. Both paths run for the life of the device. */
void app_main(void)
{
#if CONFIG_IDF_TARGET_ESP32S3
    /* Allocate the queue first so the reader can publish during startup. */
    panel_init_readings();
    ve_start(VE_RX, VE_TX, panel_publish);
    touch_start(TOUCH_SDA, TOUCH_SCL, TOUCH_RESET, TOUCH_IRQ);
    panel_run(LCD_LIGHT, LCD_DC, LCD_CS, LCD_CLOCK, LCD_DATA, LCD_RESET);
#else
    /* Start at zero on each boot so a restart is visible on the console. */
    unsigned int count = 0;
    for (;;) {
        /* Print immediately so the first message confirms startup. */
        printf(heartbeat_format, CONFIG_IDF_TARGET, count++);

        /* Convert milliseconds to scheduler ticks and yield the processor
           so the idle task can run between messages. */
        vTaskDelay(pdMS_TO_TICKS(HEARTBEAT_INTERVAL_MS));
    }
#endif
}
