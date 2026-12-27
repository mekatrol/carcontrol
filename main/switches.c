#include "switches.h"
#include "board_s3.h"
#include "driver/gpio.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdlib.h>

enum {
  /* Above 2400 mV the external pull-up dominates both open branches. */
  OPEN_MV = 2400,
  /* At 1350 mV the stronger B branch starts to outweigh A alone. */
  A_MIN_MV = 1350,
  /* Below 930 mV both branches conduct in parallel. */
  B_MIN_MV = 930,
  /* Eight conversions reduce noise without delaying the next poll. */
  SAMPLES = 8,
  /* Poll every 5 ms to observe several readings per debounce interval. */
  POLL_MS = 5,
  /* Require 20000 microseconds of agreement to reject contact bounce. */
  STABLE_US = 20000,
  /* Reserve 4096 bytes for ADC calibration and logging calls. */
  STACK_BYTES = 4096,
  /* Priority 2 allows sampling during priority 1 screen updates. */
  PRIORITY = 2,
  /* Outside the four-bit mask so startup cannot look like open contacts. */
  UNKNOWN = 16,
  /* Two converter channels each report two closures in consecutive bits. */
  PAIRS = 2,
  /* Shift the second pair by two bits to preserve the first pair. */
  PAIR_BITS = 2,
  /* Negative millivolts distinguish startup from a grounded input. */
  UNREAD = -1,
};

/* Publish all closures in one operation so readers see a coherent pair. */
/* Publish each calibrated sample independently so small changes remain visible. */
static atomic_int voltage_mv[PAIRS] = {UNREAD, UNREAD};
static atomic_uint state = UNKNOWN;

/* Copy the stable four-switch mask into caller-owned writable storage without waiting.
   Return false before qualification or for a null destination. */
bool switches_read(unsigned *mask) {
  /* Take one snapshot because the sampler may publish concurrently. */
  unsigned value = atomic_load(&state);
  if (!mask || value == UNKNOWN)
    return false;
  *mask = value;
  return true;
}

/* Copy the latest millivolts and stable mask into display-owned storage without
   waiting for the sampler. A negative voltage indicates no valid sample yet. */
bool switches_snapshot(unsigned *mask, int *mv) {
  /* Copy both live voltages so the display can show changes during debounce. */
  for (unsigned i = 0; i < PAIRS; ++i)
    mv[i] = atomic_load(&voltage_mv[i]);
  return switches_read(mask);
}

/* Decode a nonnegative calibrated voltage in millivolts during sampling.
   Return the closed contact bits, assigning shared endpoints to the
   higher voltage band so every reading has one interpretation. */
static unsigned decode(int mv) {
  /* Test descending thresholds because each closure lowers the voltage. */
  if (mv > OPEN_MV)
    return 0;
  if (mv >= A_MIN_MV)
    return SWITCH_A;
  if (mv >= B_MIN_MV)
    return SWITCH_B;
  return SWITCH_A | SWITCH_B;
}

/* Own ADC2 for the lifetime of the application. FreeRTOS passes unused
   as null. Abort on setup failure and retry failed conversions after a
   polling delay. This task never returns. */
static void sample(void *unused) {
  (void)unused;
  /* Match each connector pin to its ADC2 channel so calibration uses
     the correct physical input for each resistor network. */
  const int pins[PAIRS] = {SWITCH_AB_ADC, SWITCH_CD_ADC};
  const adc_channel_t channels[PAIRS] = {ADC_CHANNEL_4, ADC_CHANNEL_5};
  adc_oneshot_unit_handle_t adc;
  adc_cali_handle_t calibration[PAIRS];
  const adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_2};
  const adc_oneshot_chan_cfg_t channel = {
      .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &adc));
  /* Keep separate timers so bounce on one pin cannot delay the other. */
  unsigned candidate[PAIRS] = {UNKNOWN, UNKNOWN};
  unsigned stable[PAIRS] = {UNKNOWN, UNKNOWN};
  int64_t since[PAIRS] = {0};
  for (unsigned i = 0; i < PAIRS; ++i) {
    /* Remove internal bias so only the external resistors set the voltage. */
    ESP_ERROR_CHECK(gpio_set_pull_mode(pins[i], GPIO_FLOATING));
    /* Calibrate each channel at its configured range to compare millivolts. */
    const adc_cali_curve_fitting_config_t curve = {
        .unit_id = unit.unit_id, .chan = channels[i],
        .atten = channel.atten, .bitwidth = channel.bitwidth};
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, curve.chan, &channel));
    ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&curve, &calibration[i]));
  }

  for (;;) {
    /* Sample both networks before publishing a single four-contact mask. */
    for (unsigned pair = 0; pair < PAIRS; ++pair) {
      /* Discard partial batches because a timeout can leave stale counts. */
      int sum = 0;
      esp_err_t result = ESP_OK;
      for (int i = 0; i < SAMPLES; ++i) {
        int raw;
        result = adc_oneshot_read(adc, channels[pair], &raw);
        if (result != ESP_OK)
          break;
        sum += raw;
      }
      /* Round the mean before converting to reduce truncation bias. */
      int mv;
      if (result == ESP_OK)
        result = adc_cali_raw_to_voltage(calibration[pair], (sum + SAMPLES / 2) / SAMPLES, &mv);
      if (result != ESP_OK) {
        /* Restart qualification because the missing interval is unknown. */
        candidate[pair] = UNKNOWN;
      } else {
        /* Use elapsed time so scheduling jitter cannot shorten debounce. */
        atomic_store(&voltage_mv[pair], mv);
        unsigned next = decode(mv) << (pair * PAIR_BITS);
        int64_t now = esp_timer_get_time();
        if (next != candidate[pair]) {
          candidate[pair] = next;
          since[pair] = now;
        } else if (now - since[pair] >= STABLE_US) {
          /* Accept only after uninterrupted agreement to reject contact bounce. */
          stable[pair] = next;
        }
      }
    }
    /* Wait for both inputs so startup cannot report guessed closures. */
    unsigned combined = stable[0] | stable[1];
    if (!(combined & UNKNOWN) && combined != atomic_load(&state)) {
      /* Log changes only so steady inputs do not flood the serial console. */
      atomic_store(&state, combined);
      ESP_LOGI("switches", "GPIO15 %d mV A=%d B=%d GPIO16 %d mV C=%d D=%d",
               atomic_load(&voltage_mv[0]), (combined & SWITCH_A) != 0,
               (combined & SWITCH_B) != 0, atomic_load(&voltage_mv[1]),
               (combined & SWITCH_C_CLOSED) != 0, (combined & SWITCH_D_CLOSED) != 0);
    }
    /* Yield even after errors so other tasks can run. */
    vTaskDelay(pdMS_TO_TICKS(POLL_MS) + 1);
  }
}

/* Launch the sole ADC owner once at boot without waiting for readings.
   Abort if allocation fails because no task could publish contact states. */
void switches_start(void) {
  /* Name the worker for scheduler diagnostics. */
  if (xTaskCreate(sample, "switches", STACK_BYTES, NULL, PRIORITY, NULL) != pdPASS)
    abort();
}
