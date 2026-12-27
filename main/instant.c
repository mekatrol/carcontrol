#include "sdkconfig.h"
#if CONFIG_CAR_INSTANT_READOUT
#include "aes/esp_aes.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nvs_flash.h"
#include "panel.h"
#include <string.h>
#include <stdlib.h>

enum {
    /* Report every five million microseconds to cover one display timeout. */
    REPORT_US = 5000000,
    /* A Bluetooth device address contains six bytes in radio byte order. */
    MAC_BYTES = 6,
    /* Each compact address byte uses two hexadecimal digits. */
    MAC_DIGITS = 2,
    /* Each printed byte occupies two digits and one separator except the last. */
    MAC_STRIDE = 3,
    /* AES uses a 16-byte block and this device uses a 16-byte key. */
    BLOCK_BYTES = 16,
    /* Each byte contains eight bits for converting the key length. */
    BYTE_BITS = 8,
    /* Each hexadecimal digit represents four bits, two digits per byte. */
    HEX_BITS = 4,
    /* Victron's Bluetooth company identifier occupies the first two bytes. */
    COMPANY = 0x02e1,
    /* Byte two identifies a product advertisement with encrypted data. */
    PRODUCT = 0x10,
    /* Byte six follows the readout type and selects the battery monitor layout shared by SmartShunts. */
    MONITOR = 0x02,
    /* Bytes seven and eight carry the little-endian packet counter. */
    COUNTER = 7,
    /* Byte nine repeats the first key byte for early rejection. */
    KEY_HINT = 9,
    /* The encrypted record starts after the ten-byte manufacturer header. */
    HEADER = 10,
    /* Charge ends at bit 119 of the plaintext, requiring fifteen bytes. */
    PAYLOAD = 15,
    /* Two auxiliary input bits precede the signed current in byte eight. */
    AUX_BITS = 2,
    /* The low four bits of byte thirteen belong to consumed amp-hours. */
    CONSUMED_BITS = 4,
    /* Keep the ten charge bits because the remaining two bits are unused. */
    CHARGE_MASK = 0x3ff,
    /* The ten-bit charge field uses tenths of a percent up to 100 percent. */
    MAX_CHARGE = 1000,
    /* The largest positive signed voltage code signals unavailable data. */
    NO_VOLTAGE = 0x7fff,
    /* The largest positive signed 22-bit current code signals missing data. */
    NO_CURRENT = 0x1fffff,
    /* The sign bit of a 16-bit voltage indicates negative centivolts. */
    VOLTAGE_SIGN = 0x8000,
    /* The sign bit of a 22-bit current indicates negative milliamps. */
    CURRENT_SIGN = 0x200000,
    /* Divide centivolts by 100 to publish volts. */
    CENTIVOLTS = 100,
    /* Divide milliamps by 1000 to publish amperes. */
    MILLIAMPS = 1000,
    /* Divide tenths by ten to publish percent. */
    TENTHS = 10,
};

/* Keep the binary advertising key for the lifetime of the scanning task
   so each packet can be checked without parsing the configuration again. */
static uint8_t key[BLOCK_BYTES];

/* Store the selected address in NimBLE byte order for comparison before
   parsing any advertisement from another vehicle. */
static uint8_t target[MAC_BYTES];

/* An empty setting permits address discovery only so an unconfigured
   dashboard cannot display a nearby vehicle's measurements. */
static const bool discovery = sizeof(CONFIG_CAR_SHUNT_MAC) == 1;

/* Use a stable serial log tag so the operator can isolate radio diagnostics. */
static const char tag[] = "instant";

/* Count reports on the host task alone so diagnostics need no locks. */
static unsigned reports;
/* Count Victron advertisements to distinguish radio reception from device filtering. */
static unsigned victron;
/* Count battery monitor headers to identify unsupported record layouts. */
static unsigned monitors;
/* Count matching hints to identify packets eligible for decryption. */
static unsigned matches;
/* Count cipher errors to distinguish hardware failures from missing fields. */
static unsigned cipher_errors;
/* Count rejected measurements to identify unavailable or invalid readings. */
static unsigned invalid;
/* Count published samples to compare reception with the display timeout. */
static unsigned published;

/* Inspect a manufacturer field during a scan callback. address borrows
   six bytes in NimBLE order for discovery logging. data borrows
   length bytes from NimBLE until the callback returns. Publish a complete
   sample without waiting for drawing, or silently discard malformed,
   unrelated, unavailable or undecipherable measurements. */
static void decode(const uint8_t *address, const uint8_t *data, size_t length) {
    /* Check the company identifier first so nearby devices do not inflate
       the Victron count. Require both bytes before reading the identifier. */
    if (length < sizeof(uint16_t) || (data[0] | data[1] << BYTE_BITS) != COMPANY) {
        return;
    }
    ++victron;

    /* Require a complete record before checking its layout so truncated
       advertisements cannot cause reads beyond the radio buffer. */
    if (length < HEADER + PAYLOAD || data[2] != PRODUCT || data[6] != MONITOR) {
        return;
    }
    ++monitors;

    /* Print the address in conventional order for copying into sdkconfig.
       Stop here so discovery never decrypts or publishes any reading. */
    if (discovery) {
        ESP_LOGI(tag, "SmartShunt candidate MAC=%02X:%02X:%02X:%02X:%02X:%02X",
                 address[5], address[4], address[3], address[2], address[1], address[0]);
        return;
    }

    /* Filter unrelated monitors before decryption without logging key bytes. */
    if (data[KEY_HINT] != key[0]) {
        return;
    }
    ++matches;

    /* AES counter mode encrypts a counter and combines it with the radio
       bytes to recover plaintext. Start with the packet counter followed
       by zeroes. All required fields fit in the first block, so counter
       increment order never affects this reading. */
    uint8_t counter[BLOCK_BYTES] = {data[COUNTER], data[COUNTER + 1]};
    uint8_t stream[BLOCK_BYTES] = {0};
    uint8_t plain[PAYLOAD];
    size_t offset = 0;
    esp_aes_context aes;
    esp_aes_init(&aes);
    int result = esp_aes_setkey(&aes, key, BLOCK_BYTES * BYTE_BITS);
    if (!result) {
        /* Limit decryption to the known layout to tolerate future extensions. */
        result = esp_aes_crypt_ctr(&aes, PAYLOAD, &offset, counter, stream,
                                   data + HEADER, plain);
    }
    esp_aes_free(&aes);
    if (result) {
        ++cipher_errors;
        /* A failed cipher operation leaves the output unsuitable for display. */
        return;
    }

    /* Assemble little-endian fields with the least significant byte first.
       Skip time remaining, alarms and auxiliary readings because the panel
       only needs voltage, current and charge. */
    int voltage = plain[2] | plain[3] << BYTE_BITS;
    int current = (plain[8] | plain[9] << BYTE_BITS |
                   plain[10] << (2 * BYTE_BITS)) >> AUX_BITS;
    int charge = ((plain[13] | plain[14] << BYTE_BITS) >> CONSUMED_BITS) & CHARGE_MASK;

    /* Reject missing codes and impossible percentages so bad packets
       cannot extend the lifetime of a previous valid reading. */
    if (voltage == NO_VOLTAGE || current == NO_CURRENT || charge > MAX_CHARGE) {
        ++invalid;
        return;
    }

    /* Subtract the full field range when the sign bit is set to recover
       negative readings without relying on signed shifts or bitfields. */
    if (voltage & VOLTAGE_SIGN) {
        voltage -= 2 * VOLTAGE_SIGN;
    }
    if (current & CURRENT_SIGN) {
        current -= 2 * CURRENT_SIGN;
    }

    /* Convert the wire units before replacing the dashboard sample atomically. */
    panel_publish((ve_sample_t){
        .voltage = (float)voltage / CENTIVOLTS,
        .current = (float)current / MILLIAMPS,
        .charge = (float)charge / TENTHS,
    });
    /* Count only delivered readings so failures remain visible in the log. */
    ++published;
}

/* Handle discovery events on the Bluetooth host task. event is a borrowed
   NimBLE event valid only during this call. unused is always NULL because
   the scanner has one configured key. Return zero to keep scanning even
   when an advertisement is malformed. Never wait for a display update. */
static int receive(struct ble_gap_event *event, void *unused) {
    /* Only discovery reports contain advertisement bytes. Let NimBLE
       locate the manufacturer field because other fields can precede it. */
    if (event->type == BLE_GAP_EVENT_DISC) {
        /* Count all reports before parsing to detect unrelated radio traffic. */
        ++reports;
        /* Report cumulative counts at most once per timeout interval so
           busy radio traffic cannot flood the serial port. */
        static int64_t last_report;
        int64_t now = esp_timer_get_time();
        if (now - last_report >= REPORT_US) {
            last_report = now;
            ESP_LOGI(tag, "BLE=%u Victron=%u monitor=%u hint=%u cipher_errors=%u invalid=%u samples=%u",
                     reports, victron, monitors, matches, cipher_errors, invalid, published);
        }

        /* Reject foreign addresses before parsing their data. Keep counting
           radio traffic so a wrong address is distinguishable from silence. */
        const uint8_t *address = event->disc.addr.val;
        if (!discovery && memcmp(address, target, sizeof(target))) {
            return 0;
        }
        struct ble_hs_adv_fields fields;
        if (!ble_hs_adv_parse_fields(&fields, event->disc.data,
                                     event->disc.length_data) && fields.mfg_data) {
            /* Consume borrowed bytes before NimBLE reuses the radio buffer. */
            decode(address, fields.mfg_data, fields.mfg_data_len);
        }
    }
    return 0;
}

/* Start discovery when NimBLE synchronizes with the controller at boot
   or after a reset. Takes no arguments and returns after scheduling the
   scan. Abort on setup failure because no reports could arrive. */
static void scan(void) {
    /* Select the controller's available address and listen without sending
       requests. Keep repeated readings for freshness and suppress duplicate
   discovery reports to limit address logging. */
    uint8_t address;
    const struct ble_gap_disc_params parameters = {
        .passive = true,
        .filter_duplicates = discovery,
    };
    if (ble_hs_id_infer_auto(false, &address) ||
        ble_gap_disc(address, BLE_HS_FOREVER, &parameters, receive, NULL)) {
        /* Restart through the panic handler if discovery cannot run. */
        abort();
    }
    /* Confirm discovery started even when no advertisements arrive. */
    ESP_LOGI(tag, "Passive scan started");
}

/* Run the host event loop on the task created by NimBLE after startup.
   unused is NULL because configuration lives for the whole boot. Block
   until the host stops, then release the task through the port driver. */
static void host_task(void *unused) {
    /* Let the host dispatch radio events independently of rendering. */
    nimble_port_run();
    /* Release the worker if the host loop ever exits. */
    nimble_port_freertos_deinit();
}

/* Start the sole passive receiver once after the panel queue exists.
   Read the build-time address and key without logging the key. Return without
   starting Bluetooth for malformed settings so the panel warns
   about missing data. Abort on storage or controller initialization errors.
   Successful startup schedules the host without waiting for radio traffic. */
void instant_start(void) {
    /* Define accepted hexadecimal digits for both settings so invalid input cannot
       silently select a different device. */
    static const char digits[] = "0123456789abcdefABCDEF";
    const char *mac = CONFIG_CAR_SHUNT_MAC;
    if (discovery) {
        /* Explain why the dashboard stays empty until a device is selected. */
        ESP_LOGW(tag, "Discovery only: set CONFIG_CAR_SHUNT_MAC in sdkconfig.esp32s3");
    } else {
        /* Accept the compact app format or the colon-separated serial
           format. Check the length first to keep every pair in bounds. */
        const size_t length = strlen(mac);
        const bool compact = length == MAC_BYTES * MAC_DIGITS;
        if (!compact && length != MAC_BYTES * MAC_STRIDE - 1) {
            ESP_LOGW(tag, "Invalid SmartShunt MAC, expected AABBCCDDEEFF or AA:BB:CC:DD:EE:FF");
            return;
        }
        for (size_t i = 0; i < MAC_BYTES; ++i) {
            /* Check each pair and any required separator before conversion
               because strtoul alone accepts partial numbers and whitespace. */
            const char *part = mac + i * (compact ? MAC_DIGITS : MAC_STRIDE);
            if (strspn(part, digits) < MAC_DIGITS ||
                (!compact && i + 1 < MAC_BYTES && part[MAC_DIGITS] != ':')) {
                ESP_LOGW(tag, "Invalid SmartShunt MAC, expected AABBCCDDEEFF or AA:BB:CC:DD:EE:FF");
                return;
            }
            /* Isolate one byte so conversion stops before the next compact
               pair. Reverse printed order to match NimBLE's address array. */
            char pair[] = {part[0], part[1], '\0'};
            target[MAC_BYTES - 1 - i] = strtoul(pair, NULL, 1 << HEX_BITS);
        }
    }

    /* Require a complete key for normal reception. Discovery needs no key
       because it stops before the encrypted payload. */
    const char *text = CONFIG_CAR_SHUNT_KEY;
    if (!discovery && (strlen(text) != 2 * BLOCK_BYTES || strspn(text, digits) != 2 * BLOCK_BYTES)) {
        /* Report the configuration problem without exposing any key bytes. */
        ESP_LOGW(tag, "Set the 32-digit SmartShunt advertising key in menuconfig");
        return;
    }

    /* Convert each validated pair in display order because the first
       printed byte is also the hint in the manufacturer header. */
    for (size_t i = 0; i < BLOCK_BYTES && !discovery; ++i) {
        char pair[] = {text[2 * i], text[2 * i + 1], '\0'};
        key[i] = strtoul(pair, NULL, 1 << HEX_BITS);
    }

    /* Initialize persistent controller storage before starting the host
       and install the synchronization callback before events can arrive. */
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(nimble_port_init());
    ble_hs_cfg.sync_cb = scan;
    nimble_port_freertos_init(host_task);
}
#endif
