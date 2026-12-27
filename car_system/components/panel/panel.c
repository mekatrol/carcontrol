#include <stdlib.h>
#include <limits.h>
#include "panel.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_attr.h"

enum {
    /* Both axes span 240 pixels on this square controller memory. */
    SIDE = 240,
    /* Two bytes hold the five red, six green and five blue bits. */
    BYTES = 2,
    /* Use 20 MHz for conservative timing on the onboard SPI traces. */
    CLOCK_HZ = 20000000,
    /* Hold reset low for 20 ms to clear the controller state. */
    RESET_MS = 20,
    /* Allow 120 ms for reset and sleep exit before further commands. */
    SETTLE_MS = 120,
    /* Show each color for 1000 ms so the operator can inspect it. */
    FRAME_MS = 1000,
    /* Leave four pixels clear of the bezel so the entire ring is visible. */
    RADIUS = SIDE / 2 - 4,
    /* A single pixel of radial thickness checks fine detail. */
    INNER_RADIUS = RADIUS - 1,
    /* A 24-pixel mark reaches inside the circular viewing area. */
    MARK = 24,
    /* Each RGB565 mask isolates one channel to reveal wiring or order errors. */
    RED = 0xf800,
    GREEN = 0x07e0,
    BLUE = 0x001f,
    /* All channels on reveal dead pixels against a bright background. */
    WHITE = 0xffff,
    /* All channels off reveal stuck pixels and light leakage. */
    BLACK = 0,
};

/* Keep one aligned row in internal RAM so DMA can reuse it after each write. */
DMA_ATTR static uint16_t row[SIDE];

static void send(spi_device_handle_t device, int dc, bool payload,
                 const void *bytes, size_t count)
{
    /* Select the interpretation before chip select falls, then wait for
       completion so the caller can safely reuse the source memory. */
    ESP_ERROR_CHECK(gpio_set_level(dc, payload));
    spi_transaction_t transfer = {
        .length = count * CHAR_BIT,
        .tx_buffer = bytes,
    };
    ESP_ERROR_CHECK(spi_device_polling_transmit(device, &transfer));
}

static void command(spi_device_handle_t device, int dc, uint8_t address,
                    const uint8_t *values, size_t count)
{
    /* The controller latches one register address before its optional data. */
    send(device, dc, false, &address, sizeof(address));
    if (count) {
        send(device, dc, true, values, count);
    }
}

static void initialize(spi_device_handle_t device, int dc)
{
    /* GC9A01A vendor register stream. Each record starts with the register
       and payload byte count. Preserve the order because the first writes
       unlock the internal power, gate timing and gamma registers. */
    static const uint8_t sequence[] = {
        0xef,0, 0xeb,1,0x14, 0xfe,0, 0xef,0, 0xeb,1,0x14,
        0x84,1,0x40, 0x85,1,0xff, 0x86,1,0xff, 0x87,1,0xff,
        0x88,1,0x0a, 0x89,1,0x21, 0x8a,1,0, 0x8b,1,0x80,
        0x8c,1,1, 0x8d,1,1, 0x8e,1,0xff, 0x8f,1,0xff,
        0xb6,2,0,0x20, 0x36,1,0x08, 0x3a,1,0x05,
        0x90,4,8,8,8,8, 0xbd,1,6, 0xbc,1,0,
        0xff,3,0x60,1,4, 0xc3,1,0x13, 0xc4,1,0x13, 0xc9,1,0x22,
        0xbe,1,0x11, 0xe1,2,0x10,0x0e, 0xdf,3,0x21,0x0c,2,
        0xf0,6,0x45,9,8,8,0x26,0x2a, 0xf1,6,0x43,0x70,0x72,0x36,0x37,0x6f,
        0xf2,6,0x45,9,8,8,0x26,0x2a, 0xf3,6,0x43,0x70,0x72,0x36,0x37,0x6f,
        0xed,2,0x1b,0x0b, 0xae,1,0x77, 0xcd,1,0x63,
        0x70,9,7,7,4,0x0e,0x0f,9,7,8,3, 0xe8,1,0x34,
        0x62,12,0x18,0x0d,0x71,0xed,0x70,0x70,0x18,0x0f,0x71,0xef,0x70,0x70,
        0x63,12,0x18,0x11,0x71,0xf1,0x70,0x70,0x18,0x13,0x71,0xf3,0x70,0x70,
        0x64,7,0x28,0x29,0xf1,1,0xf1,0,7,
        0x66,10,0x3c,0,0xcd,0x67,0x45,0x45,0x10,0,0,0,
        0x67,10,0,0x3c,0,0,0,1,0x54,0x10,0x32,0x98,
        0x74,7,0x10,0x85,0x80,0,0,0x4e,0, 0x98,2,0x3e,7,
        0x21,0, 0x11,0,
    };
    /* Advance past each payload so embedded bytes never become commands. */
    for (size_t offset = 0; offset < sizeof(sequence);) {
        uint8_t address = sequence[offset++];
        size_t count = sequence[offset++];
        command(device, dc, address, sequence + offset, count);
        offset += count;
    }
    /* Wait for the internal voltages to stabilize before enabling scanout. */
    vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));
    /* Register 0x29 turns on display scanning after sleep exit. */
    const uint8_t display_on = 0x29;
    command(device, dc, display_on, NULL, 0);
}

static void draw(spi_device_handle_t device, int dc, uint16_t color, bool marks)
{
    /* Both address ranges use inclusive big-endian endpoints. The high
       bytes are zero because all coordinates fit in one byte. */
    static const uint8_t bounds[] = {0, 0, 0, SIDE - 1};
    /* Set columns and rows before restarting the pixel cursor at the origin. */
    const uint8_t columns = 0x2a;
    const uint8_t rows = 0x2b;
    const uint8_t write_pixels = 0x2c;
    command(device, dc, columns, bounds, sizeof(bounds));
    command(device, dc, rows, bounds, sizeof(bounds));
    command(device, dc, write_pixels, NULL, 0);

    /* Use doubled coordinates to center the circle between the two middle
       pixels. Squared distances avoid rounding errors from square roots. */
    for (int y = 0; y < SIDE; y++) {
        for (int x = 0; x < SIDE; x++) {
            uint16_t pixel = color;
            if (marks) {
                int dx = 2 * x - (SIDE - 1);
                int dy = 2 * y - (SIDE - 1);
                int distance = dx * dx + dy * dy;
                if (distance <= 4 * RADIUS * RADIUS &&
                    distance > 4 * INNER_RADIUS * INNER_RADIUS) {
                    pixel = WHITE;
                } else if (distance <= 4 * INNER_RADIUS * INNER_RADIUS) {
                    /* Four equal ticks point inward from the ring. Their
                       colors identify each direction even if axes are swapped. */
                    if (abs(dx) < MARK && abs(dy) > 2 * (INNER_RADIUS - MARK)) {
                        pixel = dy < 0 ? RED : BLUE;
                    } else if (abs(dy) < MARK && abs(dx) > 2 * (INNER_RADIUS - MARK)) {
                        pixel = dx < 0 ? GREEN : WHITE;
                    }
                }
            }
            /* Swap the little-endian CPU word so SPI sends its high byte first. */
            row[x] = __builtin_bswap16(pixel);
        }
        /* The controller advances to the next row after the last column. */
        send(device, dc, true, row, sizeof(row));
    }
}

void panel_test(int light, int dc, int cs, int clock, int data, int reset)
{
    /* Configure the control lines separately from the SPI peripheral so
       the backlight stays off while reset clears the display memory. */
    gpio_config_t outputs = {
        .pin_bit_mask = BIT64(light) | BIT64(dc) | BIT64(reset),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&outputs));
    ESP_ERROR_CHECK(gpio_set_level(light, 0));
    ESP_ERROR_CHECK(gpio_set_level(reset, 0));
    vTaskDelay(pdMS_TO_TICKS(RESET_MS));
    ESP_ERROR_CHECK(gpio_set_level(reset, 1));
    vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));

    /* Route the write-only bus through SPI2 so flash retains its own bus.
       Disabled input and quad pins use the ESP-IDF sentinel of -1. */
    spi_bus_config_t bus = {
        .mosi_io_num = data,
        .sclk_io_num = clock,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = SIDE * BYTES,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    /* Default mode zero samples on rising edges. One queued transfer is
       sufficient because polling finishes each row before the next begins. */
    spi_device_interface_config_t config = {
        .clock_speed_hz = CLOCK_HZ,
        .spics_io_num = cs,
        .queue_size = 1,
    };
    spi_device_handle_t device;
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &config, &device));
    initialize(device, dc);
    draw(device, dc, BLACK, false);
    ESP_ERROR_CHECK(gpio_set_level(light, 1));

    /* Repeat the solid frames and orientation chart for hands-free inspection. */
    static const uint16_t colors[] = {BLACK, WHITE, RED, GREEN, BLUE};
    for (;;) {
        for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
            draw(device, dc, colors[i], false);
            vTaskDelay(pdMS_TO_TICKS(FRAME_MS));
        }
        draw(device, dc, BLACK, true);
        vTaskDelay(pdMS_TO_TICKS(FRAME_MS));
    }
}
