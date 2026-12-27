#include "touch.h"
#include "debounce.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

enum {
    /* Seven-bit CST816S address on the shared sensor bus. */
    ADDRESS = 0x15,
    /* Standard-mode 100 kHz allows the shared lines time to rise. */
    BUS_HZ = 100000,
    /* Register 2 reports the number of fingers, independent of gestures. */
    POINTS = 2,
    /* Hold reset for 10 ms to exceed the original 5 ms pulse. */
    RESET_MS = 10,
    /* Allow 50 ms for the controller to restart before reading. */
    BOOT_MS = 50,
    /* Bound a stalled read to 20 ms so the screen can keep cycling. */
    TIMEOUT_MS = 20,
    /* Check every 10 ms during contact to sample the debounce window. */
    SAMPLE_MS = 10,
    /* Convert frame deadlines to the timer's microsecond units. */
    US_PER_MS = 1000,
};

static i2c_master_dev_handle_t device;
static SemaphoreHandle_t ready;
static debounce_t state;

static void signal_touch(void *arg)
{
    /* Coalesce interrupts while drawing and leave bus access to the task. */
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(ready, &wake);
    if (wake) {
        portYIELD_FROM_ISR();
    }
}

void touch_start(int sda, int scl, int reset, int irq)
{
    /* Let the driver select a free port for the shared two-wire bus. */
    i2c_master_bus_config_t bus_config = {
        .i2c_port = -1,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus));
    i2c_device_config_t config = {
        .device_address = ADDRESS,
        .scl_speed_hz = BUS_HZ,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &config, &device));

    /* Pulse the active-low reset to start from a known controller state. */
    ESP_ERROR_CHECK(gpio_set_direction(reset, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(reset, false));
    vTaskDelay(pdMS_TO_TICKS(RESET_MS));
    ESP_ERROR_CHECK(gpio_set_level(reset, true));
    vTaskDelay(pdMS_TO_TICKS(BOOT_MS));

    /* Wake on the rising edge used by the original driver. */
    ready = xSemaphoreCreateBinary();
    ESP_ERROR_CHECK(ready ? ESP_OK : ESP_ERR_NO_MEM);
    gpio_config_t input = {
        .pin_bit_mask = BIT64(irq),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_POSEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&input));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(irq, signal_touch, NULL));
}

bool touch_wait(int timeout_ms)
{
    /* Preserve the deadline across interrupts so a hold cannot stall rotation. */
    int64_t deadline = esp_timer_get_time() + timeout_ms * US_PER_MS;
    for (;;) {
        int64_t remaining = deadline - esp_timer_get_time();
        if (remaining <= 0) {
            return false;
        }
        /* Sleep until an interrupt when idle. Poll during contact to detect
           release even when the controller sends no release interrupt. */
        bool active = state.candidate || state.pressed;
        int wait_ms = remaining / US_PER_MS;
        if (active && wait_ms > SAMPLE_MS) {
            wait_ms = SAMPLE_MS;
        }
        if (!xSemaphoreTake(ready, pdMS_TO_TICKS(wait_ms) + 1) && !active) {
            return false;
        }
        /* Ignore failed transfers so a bus error cannot fabricate a release. */
        const uint8_t reg = POINTS;
        uint8_t points;
        if (i2c_master_transmit_receive(device, &reg, sizeof(reg), &points,
                                        sizeof(points), TIMEOUT_MS) == ESP_OK &&
            debounce_press(&state, points != 0, esp_timer_get_time())) {
            return true;
        }
    }
}
