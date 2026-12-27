#include "palette.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "panel.h"
#include "dashboard.h"
#include "esp_timer.h"
#include "esp_pm.h"
#include "sdkconfig.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_attr.h"
#include <stdlib.h>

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
    /* Update the countdown five times per second between touch events. */
    MENU_MS = 200,
    /* Convert the monotonic clock from microseconds to milliseconds. */
    US_PER_MS = 1000,
    /* Hold each sample for three seconds to allow visual comparison. */
    FRAME_MS = 3000,
    /* Allow five seconds between valid shunt reports before warning that
       displayed measurements may be outdated. */
    LINK_TIMEOUT_MS = 5000,
};

/* Keep one aligned row in internal RAM so DMA can reuse it after each write. */
DMA_ATTR static uint16_t row[SIDE];

/* Transmit count bytes from bytes on the configured SPI device. Set the
   dc GPIO high for payload data or low for a register address before the
   transfer starts. Wait for completion so the caller can reuse the buffer
   or change dc safely. Abort on driver errors to avoid a partial frame. */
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

/* Write address to the panel device through the dc selection GPIO. Send
   count bytes from values only when count is positive, allowing NULL for
   commands without arguments. Keep both transfers synchronous because the
   controller must latch the address before interpreting the payload. */
static void command(spi_device_handle_t device, int dc, uint8_t address,
                    const uint8_t *values, size_t count)
{
    /* The controller latches one register address before its optional data. */
    send(device, dc, false, &address, sizeof(address));
    if (count) {
        send(device, dc, true, values, count);
    }
}

/* Restore the panel at startup and after light sleep while the light is off.
   Use the initialized SPI device, active-low reset GPIO and dc to select
   commands and data. Walk the ordered register records by their byte counts
   so payload bytes cannot become commands. Wait for the controller to leave
   sleep before enabling scanning. Transfer failures stop startup. */
static void initialize(spi_device_handle_t device, int dc, int reset)
{
    /* Hold reset low for RESET_MS milliseconds and allow SETTLE_MS
       milliseconds for startup because sleep can disturb the control pins
       and leave the display controller in an unknown register state. */
    ESP_ERROR_CHECK(gpio_set_level(reset, 0));
    vTaskDelay(pdMS_TO_TICKS(RESET_MS));
    ESP_ERROR_CHECK(gpio_set_level(reset, 1));
    vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));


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

enum {
    /* Send 0x28 to stop scanning before sleep. */
    DISPLAY_OFF = 0x28,
    /* Enter low power mode after scanning stops to save battery power. */
    SLEEP_IN = 0x10,
    /* Center the padlock horizontally so it sits in the lower dial gap. */
    CHECK_X = SIDE / 2,
    /* Leave 36 pixels below the center for the full touch target. */
    CHECK_Y = SIDE - 36,
    /* A 23-pixel half width fits the icon between the arc endpoints. */
    CHECK_RADIUS = 23,
    /* A 36-pixel radius gives fingers room beyond the visible icon. */
    TOUCH_RADIUS = 36,
};

/* Paint the padlock on scanline y (0 through 239) in the shared RGB565
   row before transfer. Only the icon bounds change and no I/O occurs. */
static void draw_padlock(int y)
{
    int dy = y - CHECK_Y;
    if (abs(dy) > CHECK_RADIUS) {
        return;
    }
    for (int dx = -CHECK_RADIUS; dx <= CHECK_RADIUS; dx++) {
        /* Round the corners by 10 pixels to fit the circular dial. */
        const int radius = 10;
        int corner_x = abs(dx) - (CHECK_RADIUS - radius);
        int corner_y = abs(dy) - (CHECK_RADIUS - radius);
        if (corner_x > 0 && corner_y > 0 &&
            corner_x * corner_x + corner_y * corner_y > radius * radius) {
            continue;
        }
        /* Use 10 pixels for the shackle half to fit inside the body. */
        const int shackle_half = 10;
        /* Use 16 pixels for the shackle height to leave room above the body. */
        const int shackle_height = 16;
        /* Use 7 pixels for the opening half to leave three pixels of metal on each side. */
        const int opening_half = 7;
        /* Use 13 pixels for the opening height to leave three pixels across the top. */
        const int opening_height = 13;
        /* Use 14 pixels for the body half to extend beyond the shackle. */
        const int body_half = 14;
        /* Use 4 pixels for the body top to overlap the shackle. */
        const int body_top = 4;
        /* Use 15 pixels for the body bottom to fit inside the background. */
        const int body_bottom = 15;
        /* Use 2 pixels for the key half to keep the slot narrow. */
        const int key_half = 2;
        /* Use 2 pixels for the key top to leave a gap below the shackle. */
        const int key_top = 2;
        /* Use 10 pixels for the key bottom to leave five pixels below the slot. */
        const int key_bottom = 10;
        /* Use dark RGB565 grey for the background and slot to contrast with blue. */
        const uint16_t background = 0x4208;
        bool shackle = dy <= 0 && abs(dx) <= shackle_half && dy >= -shackle_height &&
                       (abs(dx) >= opening_half || dy <= -opening_height);
        bool body = abs(dx) <= body_half && dy >= -body_top && dy <= body_bottom;
        bool keyhole = abs(dx) <= key_half && dy >= key_top && dy <= key_bottom;
        row[CHECK_X + dx] = (shackle || (body && !keyhole)) ? PANEL_BLUE : background;
    }
}

/* Replace the entire display on device using the dc selection pin, prepared
   screen and current menu. Reset the write window to the full panel so old
   pixels disappear. Convert each row to high byte first and send it before
   reusing the shared buffer. Only the display task may call this function. */
static void draw(spi_device_handle_t device, int dc, const dashboard_t *screen, const menu_t *menu,
                 bool keep_awake)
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

    /* Replace every pixel so shorter labels erase the entire old footprint. */
    for (int y = 0; y < SIDE; y++) {
        dashboard_row(screen, menu, y, row);
        if (menu->page == HOME && keep_awake) {
            draw_padlock(y);
        }
        /* Swap the CPU words so SPI sends each high byte first. */
        for (int x = 0; x < SIDE; x++) {
            row[x] = __builtin_bswap16(row[x]);
        }
        /* The controller advances to the next row after the last column. */
        send(device, dc, true, row, sizeof(row));
    }
}

typedef struct {
    /* Validated charge, current and voltage copied together for one frame. */
    ve_sample_t sample;
    /* Monotonic milliseconds since boot at publication, paired with the
       measurements so a concurrent update cannot mix ages and readings. */
    int64_t received_ms;
} timed_reading_t;

/* Keep one latest reading so rendering never blocks the serial reader. */
static QueueHandle_t readings;

/* Keep edges in order so a short tap survives a full screen transfer. */
static QueueHandle_t edges;

/* Carry the original sampling time across the display task boundary. */
typedef struct {
    /* Stable contact and pixel coordinates for the menu hit test. */
    touch_event_t event;
    /* Monotonic milliseconds at detection so drawing cannot lengthen a tap. */
    int64_t time_ms;
} timed_edge_t;

/* Sample the initialized controller indefinitely on the sole input task.
   Ignore unused because the controller and queue have static lifetime.
   Retry expired waits and block on a full queue to preserve edge order. */
static void sample_touch(void *unused)
{
    for (;;) {
        /* Reuse the longest frame interval to sleep between interrupts. */
        timed_edge_t edge;
        if (touch_wait(FRAME_MS, &edge.event)) {
            /* Capture the time before any wait for space during drawing. */
            edge.time_ms = esp_timer_get_time() / US_PER_MS;
            xQueueSend(edges, &edge, portMAX_DELAY);
        }
    }
}

/* Start sampling once after touch setup and before launching the display.
   Return when the task exists or abort if storage or creation fails. */
void panel_start_input(void)
{
    enum {
        /* Buffer eight taps across a slow redraw to retain both edges. */
        EDGE_COUNT = 16,
        /* Reserve 4096 bytes for I2C calls and the debounce filter. */
        INPUT_STACK = 4096,
        /* Priority 3 serves short contacts before UART and display work. */
        INPUT_PRIORITY = 3,
    };
    /* Identify the sampler in task listings for stack measurements. */
    static const char name[] = "touch";
    /* Allocate before scheduling because the sampler may run immediately. */
    edges = xQueueCreate(EDGE_COUNT, sizeof(timed_edge_t));
    if (!edges || xTaskCreate(sample_touch, name, INPUT_STACK, NULL,
                              INPUT_PRIORITY, NULL) != pdPASS) {
        /* Stop startup because the menu requires a working input path. */
        abort();
    }
}

/* Create the shared reading queue once before starting the serial task.
   Reserve one complete sample so a fast producer can replace old data
   without waiting for a frame. Abort on allocation failure because the display
   requires a valid queue even while it shows demo readings. */
void panel_init_readings(void) {
    /* Allocate one slot before starting UART so the first sample is retained. */
    readings = xQueueCreate(1, sizeof(timed_reading_t));
    if (!readings) {
        /* Stop startup because publishing requires allocated storage. */
        abort();
    }
}

/* Accept a validated sample by value on the serial task. Overwrite the
   single queue slot without blocking so the next frame sees a consistent
   voltage, current and charge while the reader keeps draining bytes.
   Discard the sample if initialization has not created the queue yet. */
void panel_publish(ve_sample_t sample) {
    /* Replace stale data atomically to keep all three measurements together. */
    if (readings) {
        /* Record arrival before copying both fields into the queue so slow
           rendering cannot extend the lifetime of an old measurement. */
        timed_reading_t reading = {sample, esp_timer_get_time() / US_PER_MS};
        xQueueOverwrite(readings, &reading);
    }
}

/* Retain the optional radio driver for the lifetime of the display task. */
static esp_err_t (*ble_power)(bool enabled);

/* Store callback before task creation so the display can switch the radio
   without concurrent registration. The function must remain valid indefinitely.
   NULL selects the radio-free default. This setter returns immediately. */
void panel_set_ble_power(esp_err_t (*callback)(bool enabled))
{
    /* Publish the driver before the first timeout so sleep can stop BLE. */
    ble_power = callback;
}

/* Switch power policy on the display task after blanking or before redrawing.
   sleeping selects automatic light sleep when true and normal speed otherwise.
   Wait for the optional BLE driver to finish and abort on configuration or
   radio errors. Return immediately after setup so tasks can keep running. */
static void set_sleep_policy(bool sleeping)
{
    /* Stop radio traffic before allowing clocks to stop because Bluetooth
       needs a running controller to maintain connections. */
    if (sleeping && ble_power) {
        ESP_ERROR_CHECK(ble_power(false));
    }

    /* Use the configured CPU frequency in MHz for normal operation.
       Allow the 40 MHz crystal clock during dark intervals to reduce
       consumption between UART reports and watchdog updates. */
    const int crystal_mhz = 40;
    const esp_pm_config_t policy = {
        .max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
        .min_freq_mhz = sleeping ? crystal_mhz : CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
        .light_sleep_enable = sleeping,
    };
    /* Let the scheduler sleep only when tasks and peripheral locks permit
       it so pending transfers can finish before clocks stop. */
    ESP_ERROR_CHECK(esp_pm_configure(&policy));

    /* Restore normal clocks before restarting Bluetooth so the controller
       can initialize while the screen is still dark. */
    if (!sleeping && ble_power) {
        ESP_ERROR_CHECK(ble_power(true));
    }
}

/* Own the display for the lifetime of the calling task after queue and touch
   setup. Use GPIO numbers light for backlight, dc for data selection, cs for
   chip select, clock and data for SPI and reset for controller reset. Notify
   the waiting main task supervisor after SPI setup so supervision can begin. Keep
   the backlight dark until the first frame. Hardware fades take one second
   on startup, wake and sleep, blocking this task. Select live or demo readings,
   draw the current page and wait for touch edges or timer ticks. Fatal
   hardware setup or transfer errors stop the application. */
void panel_run(int light, int dc, int cs, int clock, int data, int reset, TaskHandle_t supervisor,
               bool (*snapshot)(unsigned *mask, int *mv))
{
    /* Configure the control lines separately from the SPI peripheral so
       the backlight stays off while reset clears the display memory. */
    gpio_config_t outputs = {
        .pin_bit_mask = BIT64(light) | BIT64(dc) | BIT64(reset),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&outputs));
    ESP_ERROR_CHECK(gpio_set_level(light, 0));
    /* Use 1000 milliseconds in both directions for a one-second transition. */
    const int fade_ms = 1000;
    /* Use 1024 pulses per second so each brightness step takes one pulse. */
    const int pulse_hz = 1024;
    /* Divide each pulse into 1024 steps and activate all of them
       at peak brightness to match the original continuously lit output. */
    const int full_light = 1024;
    /* Use zero active steps to extinguish the light before sleep. */
    const int dark = 0;
    /* Reserve timer and channel zero for the panel. Ten bits provide
       fine brightness increments within each pulse. */
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = pulse_hz,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    /* Route the timed pulses to the light pin with no initial illumination
       so the controller can finish resetting in darkness. */
    ledc_channel_config_t channel = {
        .gpio_num = light,
        .speed_mode = timer.speed_mode,
        .timer_sel = timer.timer_num,
        .channel = LEDC_CHANNEL_0,
        .duty = dark,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
    /* Install the completion interrupt so the task can wait without polling. */
    ESP_ERROR_CHECK(ledc_fade_func_install(0));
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
    /* Release main after setup so supervision starts with a usable display. */
    xTaskNotifyGive(supervisor);
    initialize(device, dc, reset);
    /* Cycle through the endpoints, a shorter reading and both color
       boundaries so the display can be checked without a shunt. */
    /* Store the three readings in dashboard argument order for demo mode. */
    enum {
        /* First column holds charge in percent for the dial. */
        DEMO_CHARGE,
        /* Second column holds signed amps to show charging direction. */
        DEMO_CURRENT,
        /* Third column holds volts for the battery reading. */
        DEMO_VOLTAGE,
        /* Count the columns so each sample contains all three readings. */
        DEMO_FIELDS,
    };
    static const float samples[][DEMO_FIELDS] = {
        {100, -12.34f, 13.26f},
        {0, 0, 9.5f},
        {29.96f, -1.236f, 12.346f},
        {30, 2.5f, 12.8f},
        {60, 1.25f, 13.1f},
    };
    /* Keep the demo index independent of menu redraws and touch events. */
    const size_t sample_count = sizeof(samples) / sizeof(samples[0]);
    /* Start with the first demo reading and all lights off on home. */
    size_t index = 0;
    menu_t menu = {0};
    /* Use elapsed milliseconds so wall clock changes cannot affect taps. */
    int64_t now = esp_timer_get_time() / US_PER_MS;
    int64_t next_sample = now + FRAME_MS;
    /* Allow 60 seconds of inactivity before sleeping to conserve power. */
    const int idle_ms = 60000;
    /* Ignore touches for three seconds so waking cannot activate a control. */
    const int wake_guard_ms = 3000;
    int64_t last_touch = now;
    int64_t accept_after = now;
    /* Start dark so the first completed frame triggers the initial fade. */
    bool dark_frame = true;
    bool waking = false;
    bool pressed = false;
    bool keep_awake = false;
    bool home_hold = false;
    int64_t hold_started = 0;
    /* Require three seconds of contact to avoid accidental keep-awake changes. */
    const int lock_hold_ms = 3000;
    for (;;) {
        /* Use the current charge colour for both versions of the dial. */
        dashboard_t screen;
        timed_reading_t live;
        /* Keep the same snapshot for drawing and scheduling so a report
           arriving mid-frame cannot postpone the displayed sample's expiry. */
        bool has_live = xQueuePeek(readings, &live, 0) == pdTRUE;
        if (has_live) {
            /* Read the clock after the snapshot because the serial task
               may have published since the previous frame began. */
            dashboard_prepare(&screen, live.sample.charge, live.sample.current, live.sample.voltage);
            int64_t age_ms = esp_timer_get_time() / US_PER_MS - live.received_ms;
            screen.stale = age_ms >= LINK_TIMEOUT_MS;
        } else {
            dashboard_prepare(&screen, samples[index][DEMO_CHARGE], samples[index][DEMO_CURRENT], samples[index][DEMO_VOLTAGE]);
        }
        /* Replace only the sweep so the countdown retains the charge colour. */
        if (menu.page == LIGHTS || menu.page == RGB) {
            dashboard_set_percent(&screen, menu_percent(&menu, now));
        }
        if (menu.page != DEBUG && !keep_awake) {
            int64_t elapsed = pressed || waking ? 0 : now - last_touch;
            screen.idle_percent = 100 - elapsed * 100 / idle_ms;
        }
        /* Freeze both readings for the frame so rows agree during a transition. */
        if (menu.page == DEBUG) {
            menu.ready = snapshot(&menu.contacts, &menu.mv);
        }
        draw(device, dc, &screen, &menu, keep_awake);
        /* Reveal the completed frame so startup hides stale pixels. */
        if (dark_frame) {
            /* Fade only once per wake so ordinary redraws stay responsive. */
            ESP_ERROR_CHECK(ledc_set_fade_time_and_start(channel.speed_mode, channel.channel,
                                                        full_light, fade_ms, LEDC_FADE_WAIT_DONE));
            /* Start the full idle interval at peak brightness so startup
               and wake both give the user 60 seconds to read the screen. */
            now = esp_timer_get_time() / US_PER_MS;
            last_touch = now;
            dark_frame = false;
        }

        if (waking) {
            /* Base the touch guard on fade completion so a wake press
               cannot activate a control as the screen lights up. */
            accept_after = now + wake_guard_ms;
            waking = false;
        }

        /* Wake early on either stable edge so taps do not wait for redraws. */
        timed_edge_t edge;
        /* Refresh the countdown once per second between demo readings. */
        int wait_ms = keep_awake ? FRAME_MS : 1000;
        if (menu.page != HOME || home_hold || menu.pending) {
            wait_ms = MENU_MS;
        }
        /* Shorten the normal sleep when a report will expire sooner so
           keep-awake mode also redraws at the communication deadline. */
        if (menu.page == HOME && has_live && !screen.stale) {
            int64_t remaining_ms = live.received_ms + LINK_TIMEOUT_MS - esp_timer_get_time() / US_PER_MS;
            if (remaining_ms < wait_ms) {
                /* An expiry during drawing requires an immediate redraw. */
                wait_ms = remaining_ms > 0 ? remaining_ms : 0;
            }
        }
        /* Limit the wait to the idle deadline so drawing time cannot
           extend the countdown. Poll for a queued touch even at expiry
           so a press during drawing can still prevent sleep. */
        if (menu.page != DEBUG && !keep_awake && !pressed) {
            int64_t remaining_ms = last_touch + idle_ms - esp_timer_get_time() / US_PER_MS;
            if (remaining_ms < wait_ms) {
                wait_ms = remaining_ms > 0 ? remaining_ms : 0;
            }
        }
        bool changed = xQueueReceive(edges, &edge, pdMS_TO_TICKS(wait_ms)) == pdTRUE;
        /* Use detection time for queued contacts and current time for ticks
           so a pending release can still complete a short tap. */
        now = esp_timer_get_time() / US_PER_MS;
        if (changed) {
            /* Reset on every press and release before filtering controls
               so even a guarded touch keeps the screen awake. Holding
               prevents sleep and releasing starts a fresh idle interval. */
            pressed = edge.event.pressed;
            last_touch = now;
            if (edge.time_ms < accept_after) {
                changed = false;
            }
        }
        int64_t event_time = changed ? edge.time_ms : now;
        if (home_hold && !keep_awake && event_time - hold_started >= lock_hold_ms) {
            menu.pending = false;
            keep_awake = true;
            home_hold = false;
        }
        if (changed && pressed && menu.page == HOME) {
            bool on_lock = abs(edge.event.x - CHECK_X) <= TOUCH_RADIUS &&
                           abs(edge.event.y - CHECK_Y) <= TOUCH_RADIUS;
            /* Reserve the lock control for unlocking even between taps. */
            if (keep_awake && on_lock) {
                menu.pending = false;
                keep_awake = false;
            } else {
                /* Defer opening the menu until a short home tap ends. */
                /* A second press inside the window reserves the pending tap
                   until release, even if the finger stays down briefly. */
                if (menu.pending) {
                    menu_update(&menu, NULL, event_time);
                    if (menu.page != HOME) {
                        menu_update(&menu, &edge.event, event_time);
                        continue;
                    }
                }
                home_hold = true;
                hold_started = event_time;
            }
        } else if (changed && home_hold) {
            home_hold = false;
            /* Count the second tap from its press so release latency cannot
               expire a gesture already accepted inside the double-tap window. */
            if (menu.pending) {
                menu.activity = event_time;
            }
            touch_event_t tap = edge.event;
            tap.pressed = true;
            menu_update(&menu, &tap, event_time);
        } else if (!home_hold) {
            menu_update(&menu, changed ? &edge.event : NULL, event_time);
        }
        if (menu.page != DEBUG && !keep_awake && !pressed && now - last_touch >= idle_ms) {
            /* Wait for darkness before stopping scanning so the image stays
               visible throughout the fade and the next frame can fade in. */
            ESP_ERROR_CHECK(ledc_set_fade_time_and_start(channel.speed_mode, channel.channel,
                                                        dark, fade_ms, LEDC_FADE_WAIT_DONE));
            dark_frame = true;
            command(device, dc, DISPLAY_OFF, NULL, 0);
            command(device, dc, SLEEP_IN, NULL, 0);
            vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));

            /* Allow idle sleep only after the display has settled so its
               final command completes before the processor slows down. */
            set_sleep_policy(true);

            /* Consume the wake press and block until the next contact. */
            do {
                xQueueReceive(edges, &edge, portMAX_DELAY);
            } while (!edge.event.pressed);
            /* Restore active operation before sending display commands
               so the first frame runs at full speed. */
            set_sleep_policy(false);
            pressed = true;
            /* Restore the pixel format and scan timing before drawing
               because a sleep exit command alone cannot recover lost settings. */
            initialize(device, dc, reset);
            now = esp_timer_get_time() / US_PER_MS;
            waking = true;
        }
        /* Advance on elapsed time so taps cannot accelerate the demo. */
        if (now >= next_sample) {
            index = (index + 1) % sample_count;
            next_sample = now + FRAME_MS;
        }
    }
}
