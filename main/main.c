#include "esp_task_wdt.h"
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#if CONFIG_IDF_TARGET_ESP32S3
#include "board_s3.h"
#include "panel.h"
#include "switches.h"
#include "touch.h"
#if CONFIG_CAR_INSTANT_READOUT
/* Call once after panel_init_readings to start passive Bluetooth reception.
   Returns without waiting for a sample. An invalid key leaves the panel
   waiting for data. Bluetooth initialization failures abort startup. */
void instant_start(void);
#endif
/* Run the sole display writer after input and receiver startup. Ignore unused
   because board pins are fixed. Signal the waiting main task supplied as
   supervisor after SPI setup and before entering the permanent drawing loop.
   Hardware errors abort startup through the panel driver. */
static void display(void *supervisor) {
  /* Keep SPI ownership here so frames cannot overlap. */
  panel_run(LCD_LIGHT, LCD_DC, LCD_CS, LCD_CLOCK, LCD_DATA, LCD_RESET,
            supervisor, switches_snapshot);
}
#endif

enum {
  /* Feed every 1000 milliseconds to allow four seconds of scheduling slack. */
  FEED_MS = 1000,
  /* Allow 5000 milliseconds for transient delays before rebooting. */
  TIMEOUT_MS = 5000,
  /* Match idle priority zero so busy workers cannot hide starvation. */
  MAIN_PRIORITY = 0,
};
#if !CONFIG_IDF_TARGET_ESP32S3

/* Include the compiled chip name and a counter so the operator can verify
   the selected target and distinguish a running board from repeated resets. */
static const char heartbeat_format[] = "car_system %s heartbeat %u\n";

#endif
/* Start workers once on the ESP-IDF main task, then supervise scheduling
   indefinitely. Abort on startup or watchdog errors so a failed monitor
   cannot leave the board running without supervision. */
void app_main(void) {
#if CONFIG_IDF_TARGET_ESP32S3
  enum {
    /* Reserve 4096 bytes for drawing, menu state and SPI calls. */
    DISPLAY_STACK = 4096,
    /* Priority 1 lets both input tasks interrupt a redraw. */
    DISPLAY_PRIORITY = 1,
  };
  /* Identify the writer in task listings for stack measurements. */
  static const char name[] = "display";
  /* Allocate the queue first so the reader can publish during startup. */
  /* Start sampling before the display so early switch changes are captured. */
  switches_start();
  panel_init_readings();
#if CONFIG_CAR_INSTANT_READOUT
  /* Listen for encrypted broadcasts using the configured shunt key. */
  instant_start();
#else
  /* Read the wired shunt on the board’s dedicated receive pin. */
  ve_start(VE_RX, panel_publish);
#endif
  /* Configure interrupts before the sampler can wait for them. */
  touch_start(TOUCH_SDA, TOUCH_SCL, TOUCH_RESET, TOUCH_IRQ);
  panel_start_input();
  /* Start the writer only after its input queues exist. */
  if (xTaskCreate(display, name, DISPLAY_STACK, xTaskGetCurrentTaskHandle(),
                  DISPLAY_PRIORITY, NULL) != pdPASS) {
    /* Stop startup because no worker can display the readings. */
    abort();
  }
  /* Wait for display setup so supervision starts with all workers running. */
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
#else
  /* Start at zero on each boot so a restart is visible on the console. */
  unsigned int count = 0;
#endif
  /* Set one bit per active core so starvation on either core triggers
     the reboot handler even when the main task can still run. */
  const esp_task_wdt_config_t config = {
      .timeout_ms = TIMEOUT_MS,
      .idle_core_mask = (1U << configNUMBER_OF_CORES) - 1U,
      .trigger_panic = true,
  };
  /* Update the automatic ESP-IDF watchdog or initialize it on builds
     that defer setup until application startup. */
  esp_err_t result = esp_task_wdt_reconfigure(&config);
  if (result == ESP_ERR_INVALID_STATE) {
    /* Install the timer because automatic setup was disabled. */
    result = esp_task_wdt_init(&config);
  }
  ESP_ERROR_CHECK(result);
  /* Subscribe before lowering priority so starvation also misses our feed. */
  ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
  vTaskPrioritySet(NULL, MAIN_PRIORITY);
  for (;;) {
#if !CONFIG_IDF_TARGET_ESP32S3
    /* Print once per feed so the console identifies the running target. */
    printf(heartbeat_format, CONFIG_IDF_TARGET, count++);
#endif
    /* Reset only this subscription and sleep so idle tasks can feed theirs. */
    ESP_ERROR_CHECK(esp_task_wdt_reset());
    vTaskDelay(pdMS_TO_TICKS(FEED_MS));
  }
}
