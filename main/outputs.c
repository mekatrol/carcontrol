#include "board_s3.h"
#include "driver/gpio.h"
#include "driver/rmt_tx.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "switches.h"
#include <stdlib.h>

enum {
  /* Four header pins require four entries even when two share a switch. */
  OUTPUTS = 4,
  /* Zero pixels selects a steady voltage instead of serial data. */
  DIGITAL = 0,
  /* Low turns an active-high driver off while the switches settle. */
  OFF = 0,
  /* High enables the external driver while its switch is closed. */
  ON = 1,
  /* Three bytes carry green, red and blue intensity for one pixel. */
  COMPONENTS = 3,
  /* Match the configuration limit so even the longest strip fits. */
  MAX_PIXELS = 300,
  /* Each colour byte reaches full intensity at 255 for switch 1 white. */
  FULL = 255,
  /* Round half of 255 upward to 128 for switch 2 red. */
  HALF = 128,
  /* Output 1 occupies the first array slot and supports both presets. */
  PRIMARY = 0,
  /* Zero intensity on all three components extinguishes the strip. */
  BLACK = 0,
  /* Ten million ticks per second give 100 ns pulse resolution. */
  CLOCK_HZ = 10000000,
  /* Four ticks high distinguish a zero bit from a one bit. */
  ZERO_HIGH = 4,
  /* Eight ticks low complete the 1.2 microsecond zero bit. */
  ZERO_LOW = 8,
  /* Eight ticks high tell the pixel to store a one bit. */
  ONE_HIGH = 8,
  /* Four ticks low complete the 1.2 microsecond one bit. */
  ONE_LOW = 4,
  /* One S3 hardware memory block holds 48 pulse pairs for streaming. */
  SYMBOLS = 48,
  /* One pending frame suffices because the worker waits before reuse. */
  QUEUE_DEPTH = 1,
  /* Allow 100 ms for a frame that takes under 10 ms at maximum length. */
  FRAME_TIMEOUT_MS = 100,
  /* One scheduler tick between polls also exceeds the 280 µs latch time. */
  POLL_TICKS = 1,
  /* Reserve 4096 bytes for driver setup and transmission calls. */
  STACK_BYTES = 4096,
  /* Match the sampler's priority so display traffic cannot delay switching. */
  PRIORITY = 2,
};

/* Store the final intensities in wire order so a future settings source
   can supply independent colour and brightness for each switch. */
typedef struct {
  /* Green intensity from 0 to 255 goes first because the strip reads green
   * first. */
  uint8_t green;
  /* Red intensity from 0 to 255 follows green to address the red emitter. */
  uint8_t red;
  /* Blue intensity from 0 to 255 completes the pixel before the next green
   * byte. */
  uint8_t blue;
} pixel_t;

/* Own all output pins for the lifetime of the S3 application. FreeRTOS
   supplies unused as NULL. Clear each channel before following stable switch
   closures. Wait for each serial transfer before reusing its buffer. Abort
   on driver errors because an output could otherwise retain a stale state.
   This task never returns. */
static void drive(void *unused) {
  (void)unused;
  /* Keep the pin, switch and strip length tables in the same order so
     changing one channel's mode cannot redirect another switch. */
  const int pins[OUTPUTS] = {IO_OUTPUT_1, IO_OUTPUT_2, IO_OUTPUT_3,
                             IO_OUTPUT_4};
  const unsigned bits[OUTPUTS] = {SWITCH_A | SWITCH_B, SWITCH_C_CLOSED,
                                  SWITCH_D_CLOSED, SWITCH_D_CLOSED};
  const unsigned pixels[OUTPUTS] = {
      CONFIG_CAR_OUTPUT_1_LEDS, CONFIG_CAR_OUTPUT_2_LEDS,
      CONFIG_CAR_OUTPUT_3_LEDS, CONFIG_CAR_OUTPUT_4_LEDS};
  /* Share one frame and encoder because only one channel transmits at a time.
   */
  static pixel_t frame[MAX_PIXELS];
  static_assert(sizeof(pixel_t) == COMPONENTS, "WS2812B pixels must be packed");
  /* Keep the two switch colours independent so each can be tuned separately. */
  const pixel_t white = {FULL, FULL, FULL};
  const pixel_t red = {BLACK, HALF, BLACK};
  const pixel_t dark = {BLACK, BLACK, BLACK};
  rmt_encoder_handle_t encoder = NULL;
  rmt_channel_handle_t channels[OUTPUTS];
  const rmt_transmit_config_t transmit = {0};
  for (unsigned i = 0; i < OUTPUTS; ++i) {
    /* Preload the low level before enabling the pin to avoid a startup pulse.
     */
    ESP_ERROR_CHECK(gpio_set_level(pins[i], OFF));
    ESP_ERROR_CHECK(gpio_set_direction(pins[i], GPIO_MODE_OUTPUT));
    if (pixels[i] == DIGITAL)
      continue;

    /* Translate each byte most significant bit first into timed high and
       low intervals so the hardware maintains timing during task switches. */
    if (!encoder) {
      const rmt_bytes_encoder_config_t format = {
          .bit0 = {.level0 = ON,
                   .duration0 = ZERO_HIGH,
                   .level1 = OFF,
                   .duration1 = ZERO_LOW},
          .bit1 = {.level0 = ON,
                   .duration0 = ONE_HIGH,
                   .level1 = OFF,
                   .duration1 = ONE_LOW},
          .flags.msb_first = true};
      ESP_ERROR_CHECK(rmt_new_bytes_encoder(&format, &encoder));
    }
    /* Allocate a transmitter only for strips so digital pins stay steady. */
    const rmt_tx_channel_config_t config = {.gpio_num = pins[i],
                                            .clk_src = RMT_CLK_SRC_DEFAULT,
                                            .resolution_hz = CLOCK_HZ,
                                            .mem_block_symbols = SYMBOLS,
                                            .trans_queue_depth = QUEUE_DEPTH};
    ESP_ERROR_CHECK(rmt_new_tx_channel(&config, &channels[i]));
    ESP_ERROR_CHECK(rmt_enable(channels[i]));
  }

  /* Force the first update to clear strips that retained colour across reset.
   */
  bool initial = true;
  unsigned previous = OFF;
  for (;;) {
    /* Keep outputs off until both input networks have qualified. */
    unsigned mask = OFF;
    if (!initial)
      switches_read(&mask);
    for (unsigned i = 0; i < OUTPUTS; ++i) {
      /* Skip unchanged channels to avoid interrupting a steady signal. */
      if (!initial && !((mask ^ previous) & bits[i]))
        continue;
      /* Either assigned closure enables a digital output, including output 1.
       */
      bool closed = (mask & bits[i]) != 0;
      if (pixels[i] == DIGITAL) {
        /* Hold the selected voltage until the next qualified change. */
        ESP_ERROR_CHECK(gpio_set_level(pins[i], closed ? ON : OFF));
        continue;
      }
      /* Give switch 1 priority so full white remains available while
         switch 2 is closed. Other strips use white for their single switch. */
      pixel_t colour = closed ? white : dark;
      if (i == PRIMARY && closed && !(mask & SWITCH_A))
        colour = red;

      /* Repeat the selected green, red and blue bytes because each pixel
         consumes its own three bytes before passing data downstream. */
      for (unsigned pixel = 0; pixel < pixels[i]; ++pixel)
        frame[pixel] = colour;
      size_t bytes = pixels[i] * sizeof(pixel_t);
      ESP_ERROR_CHECK(
          rmt_transmit(channels[i], encoder, frame, bytes, &transmit));
      /* Wait for the last bit so the next channel cannot overwrite live data.
       */
      ESP_ERROR_CHECK(rmt_tx_wait_all_done(channels[i], FRAME_TIMEOUT_MS));
    }
    /* Leave the line low between frames so pixels latch the new colour. */
    initial = false;
    previous = mask;
    vTaskDelay(POLL_TICKS);
  }
}

/* Launch the sole output owner once during boot. Return after task creation
   without waiting for hardware setup. Abort if the scheduler cannot allocate
   the worker because no other task can update the pins. */
void outputs_start(void) {
  /* Identify the task in scheduler diagnostics to trace output delays. */
  static const char name[] = "outputs";
  if (xTaskCreate(drive, name, STACK_BYTES, NULL, PRIORITY, NULL) != pdPASS)
    abort();
}
