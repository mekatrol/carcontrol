#include "touch.h"
#include "debounce.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_timer.h"
#include "esp_sleep.h"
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
/* Keep the report pin available to the interrupt and reader for masking. */
static gpio_num_t report_pin;
static debounce_t state;

/* Wake the touch reader from the GPIO interrupt without accessing the bus
   in interrupt context. The driver passes an unused arg because the board
   has a single controller. Give the binary semaphore to merge pending reports
   and request a task switch if a higher priority reader becomes runnable. */
static void signal_touch(void *arg)
{
    /* Mask the level interrupt until the reader handles the report because
       a low pin would otherwise immediately interrupt the CPU again. */
    gpio_intr_disable(report_pin);
    /* Coalesce interrupts while drawing and leave bus access to the task. */
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(ready, &wake);
    if (wake) {
        portYIELD_FROM_ISR();
    }
}

/* Initialize the single touch controller before the first wait. Pass GPIO
   numbers for sda (data), scl (clock), reset (active low) and irq (report
   signal). Configure the bus, wait for reset and boot, then create the wake
   semaphore before enabling interrupts so the handler always has a target.
   Setup failures abort startup because subsequent reads require all resources. */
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

    /* Save the pin before installing the handler so it can mask the signal. */
    report_pin = irq;
    ready = xSemaphoreCreateBinary();
    ESP_ERROR_CHECK(ready ? ESP_OK : ESP_ERR_NO_MEM);
    gpio_config_t input = {
        .pin_bit_mask = BIT64(irq),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_LOW_LEVEL,
    };
    ESP_ERROR_CHECK(gpio_config(&input));
    /* The controller pulls IRQ low during a report. Arm level wake because
       the sleeping CPU cannot service the rising edge until clocks resume.
       Use the same level for the reader because wake shares the trigger. */
    ESP_ERROR_CHECK(gpio_wakeup_enable(irq, GPIO_INTR_LOW_LEVEL));
    ESP_ERROR_CHECK(esp_sleep_enable_gpio_wakeup());
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(irq, signal_touch, NULL));
}

/* Wait for a stable edge on the initialized controller. Use timeout_ms as
   the frame budget in milliseconds and event as writable output. Sleep on
   the interrupt while idle and poll during contact to detect silent releases.
   Ignore failed reads to avoid inventing edges. Return true after writing
   the level and pixel coordinates, or false with event untouched when the
   wait expires. A bus transfer already in progress can extend the wait. */
bool touch_wait(int timeout_ms, touch_event_t *event)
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
        /* Track whether the handler masked the pin so polling alone does
           not interfere with a report arriving during the bus transfer. */
        bool signalled = xSemaphoreTake(ready, pdMS_TO_TICKS(wait_ms) + 1) == pdTRUE;
        if (!signalled && !active) {
            return false;
        }
        /* Ignore failed transfers so a bus error cannot fabricate a release. */
        const uint8_t reg = POINTS;
        /* Read the count and two big-endian coordinates together so the
           position belongs to the same report as the contact level. */
        enum {
            /* First byte counts contacts for the debounce filter. */
            COUNT,
            /* Upper X bits extend horizontal positions beyond one byte. */
            X_HIGH,
            /* Lower X bits complete the horizontal pixel position. */
            X_LOW,
            /* Upper Y bits extend vertical positions beyond one byte. */
            Y_HIGH,
            /* Lower Y bits complete the vertical pixel position. */
            Y_LOW,
            /* Read through the last coordinate in one transaction. */
            REPORT_BYTES
        };
        uint8_t report[REPORT_BYTES];
        esp_err_t result = i2c_master_transmit_receive(device, &reg, sizeof(reg), report,
                                        sizeof(report), TIMEOUT_MS);
        /* Rearm even after a failed read so the next touch can wake us.
           A still-low signal queues another read after this transaction. */
        if (signalled) {
            ESP_ERROR_CHECK(gpio_intr_enable(report_pin));
        }
        if (result == ESP_OK &&
            debounce_edge(&state, report[COUNT] != 0, esp_timer_get_time())) {
            /* Only the low nibble of each high byte contains position bits. */
            const int mask = 0x0f;
            /* Shift by one byte to leave room for the low eight bits. */
            const int shift = 8;
            event->pressed = state.pressed;
            event->x = ((report[X_HIGH] & mask) << shift) | report[X_LOW];
            event->y = ((report[Y_HIGH] & mask) << shift) | report[Y_LOW];
            return true;
        }
    }
}
