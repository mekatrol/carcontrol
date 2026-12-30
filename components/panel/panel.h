#include "esp_err.h"
#include <stdbool.h>
#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

typedef struct {
	/* Volts converted from millivolts for the dashboard. */
	float voltage;
	/* Signed amperes converted from milliamperes to show discharge. */
	float current;
	/* Percent converted from tenths to show remaining charge. */
	float charge;
} battery_sample_t;

/* Create the shared reading queue once before starting the receiver task.
   Reserve one complete sample so a fast producer can replace old data
   without waiting for a frame. Abort on allocation failure because the display
   requires a valid queue while waiting for the first report. */
void panel_init_readings(void);
/* Accept a validated sample by value on the receiver task. Overwrite the
   single queue slot without blocking so the next frame sees a consistent
   voltage, current and charge while the reader keeps draining bytes.
   Discard the sample if initialization has not created the queue yet. */
void panel_publish(battery_sample_t sample);

/* Start the sole touch reader once after touch_start and before panel_run.
   Return after creating the edge queue and task or abort on failure.
   The reader sleeps between contacts and queues timed edges for the menu. */
void panel_start_input(void);

/* Own the display for the lifetime of the calling task after queue and touch
   setup. Use GPIO numbers light for backlight, dc for data selection, cs for
   chip select, clock and data for SPI and reset for controller reset. Notify
   the waiting main task supervisor after SPI setup so supervision can begin. Keep
   the backlight dark until the first frame. Hardware fades take one second
   on startup, wake and sleep, blocking this task. Select live or missing readings,
   draw the current page and wait for touch edges or timer ticks. Fatal
   hardware setup or transfer errors stop the application. The snapshot callback
   writes the stable two-switch mask without blocking and returns false until ready. */
void panel_run(int light, int dc, int cs, int clock, int data, int reset, TaskHandle_t supervisor,
               bool (*snapshot)(unsigned *mask));

/* Register the optional BLE power callback once before starting the display
   task. Use a permanent function or NULL for a build without Bluetooth.
   The display task calls it with false after blanking and true on touch wake.
   Finish stopping or restarting the host and controller before returning
   ESP_OK. Return an error on failure to abort the transition. */
void panel_set_ble_power(esp_err_t (*callback)(bool enabled));
