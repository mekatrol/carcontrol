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
  /* Outside the three-bit mask so startup cannot look like open contacts. */
  UNKNOWN = 8,
};

/* Publish all closures in one operation so readers see a coherent pair. */
/* Publish each calibrated sample independently so small changes remain visible. */
static atomic_int voltage_mv = -1;
static atomic_uint state = UNKNOWN;

/* Copy the stable three-switch mask into caller-owned writable storage without waiting.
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
  *mv = atomic_load(&voltage_mv);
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
  /* Disable both internal pulls so the external 10 kΩ resistor alone
     charges the 100 nF capacitor when switch C opens. */
  const gpio_config_t input = {
      .pin_bit_mask = 1ULL << SWITCH_C, .mode = GPIO_MODE_INPUT,
      .pull_up_en = GPIO_PULLUP_DISABLE, .pull_down_en = GPIO_PULLDOWN_DISABLE};
  ESP_ERROR_CHECK(gpio_config(&input));
  /* Leave bias to the resistor network so internal pulls cannot shift it. */
  ESP_ERROR_CHECK(gpio_set_pull_mode(SWITCH_AB_ADC, GPIO_FLOATING));
  /* Match calibration to GPIO15 on ADC2 channel 4 so raw counts can
     be compared with the documented millivolt thresholds. */
  adc_oneshot_unit_handle_t adc;
  adc_cali_handle_t calibration;
  const adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_2};
  const adc_oneshot_chan_cfg_t channel = {
      .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
  const adc_cali_curve_fitting_config_t curve = {
      .unit_id = unit.unit_id, .chan = ADC_CHANNEL_4,
      .atten = channel.atten, .bitwidth = channel.bitwidth};
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &adc));
  ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, curve.chan, &channel));
  ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&curve, &calibration));

  /* Start timing only after a complete valid batch. */
  unsigned candidate = UNKNOWN;
  int64_t since = 0;
  /* Track C separately so bounce on either input cannot reset the other. */
  unsigned digital = UNKNOWN;
  unsigned stable_c = UNKNOWN;
  unsigned stable_ab = UNKNOWN;
  int64_t digital_since = 0;
  int stable_mv = 0;
  for (;;) {
    /* Discard partial batches because a timeout can leave stale counts. */
    int sum = 0;
    esp_err_t result = ESP_OK;
    for (int i = 0; i < SAMPLES; ++i) {
      int raw;
      result = adc_oneshot_read(adc, curve.chan, &raw);
      if (result != ESP_OK)
        break;
      sum += raw;
    }
    /* Round the mean before converting to reduce truncation bias. */
    int mv;
    if (result == ESP_OK)
      result = adc_cali_raw_to_voltage(calibration, (sum + SAMPLES / 2) / SAMPLES, &mv);
    if (result != ESP_OK) {
      /* Restart qualification because the missing interval is unknown. */
      candidate = UNKNOWN;
    } else {
      /* Use elapsed time so scheduling jitter cannot shorten debounce. */
      atomic_store(&voltage_mv, mv);
      unsigned next = decode(mv);
      int64_t now = esp_timer_get_time();
      if (next != candidate) {
        candidate = next;
        since = now;
      } else if (now - since >= STABLE_US && next != atomic_load(&state)) {
        /* Retain the accepted voltage for reports triggered by C alone. */
        stable_ab = next;
        stable_mv = mv;
      }
    }
    /* Check C even after ADC errors because GPIO33 has its own circuit. */
    unsigned level = gpio_get_level(SWITCH_C) ? 0 : SWITCH_C_CLOSED;
    int64_t now = esp_timer_get_time();
    if (level != digital) {
      digital = level;
      digital_since = now;
    } else if (now - digital_since >= STABLE_US) {
      stable_c = level;
    }
    /* Wait for both initial readings so no contact is guessed at boot. */
    unsigned combined = stable_ab | stable_c;
    if (!(combined & UNKNOWN) && combined != atomic_load(&state)) {
      atomic_store(&state, combined);
      ESP_LOGI("switches", "GPIO15 %d mV A=%d B=%d GPIO33 C=%d", stable_mv,
               (combined & SWITCH_A) != 0, (combined & SWITCH_B) != 0,
               stable_c != 0);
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
