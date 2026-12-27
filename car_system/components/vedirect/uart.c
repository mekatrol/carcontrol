#include "vedirect.h"
#include "driver/uart.h"
#include "freertos/task.h"

enum {
    /* Reserve UART1 for the shunt so console output stays independent. */
    PORT = UART_NUM_1,
    /* Match the shunt's 19200 bits per second. */
    BAUD = 19200,
    /* Buffer two maximum blocks to absorb scheduling delays. */
    BUFFER = 2 * VE_LIMIT,
    /* Drain up to 128 bytes per read to keep stack usage small. */
    CHUNK = 128,
    /* Reserve 4096 stack bytes for parsing and publication. */
    STACK = 4096,
    /* Priority 1 runs above the idle task at priority 0 to drain incoming bytes. */
    PRIORITY = 1,
};

/* Name the receiver in FreeRTOS task listings so serial stalls can be traced. */
static const char task_name[] = "vedirect";

/* Keep the parser outside the task stack to preserve partial blocks. */
static ve_parser_t parser;
/* Store the callback for the lifetime of the single UART reader. */
static void (*deliver)(ve_sample_t);

/* Drain UART1 for the lifetime of the receiver task. Ignore unused because
   the single reader owns the shared parser and callback. Block until bytes
   arrive to leave CPU time for rendering. Feed only positive read counts
   so errors cannot introduce stale data into an incomplete block. */
static void receive(void *unused) {
    /* Wait for bytes without polling while the display draws. */
    uint8_t data[CHUNK];
    for (;;) {
        /* Block until data arrives and use the returned byte count because a
           read can end anywhere, including inside the checksum record. */
        int count = uart_read_bytes(PORT, data, sizeof data, portMAX_DELAY);
        if (count > 0) {
            /* Preserve block state across arbitrary driver read boundaries. */
            ve_feed(&parser, data, count, deliver);
        }
    }
}

/* Start the sole serial reader using rx and tx GPIO numbers and a persistent
   publish callback. Configure the shunt's 19200-bit-per-second format and
   receive buffer before creating the task. Store publish first because the
   task may run immediately. Return without waiting for data or abort startup
   if setup fails. The callback must return promptly to keep the buffer drained. */
void ve_start(int rx, int tx, void (*publish)(ve_sample_t)) {
    /* Select eight data bits, no parity and one stop bit for the two-wire link. */
    const uart_config_t config = {
        .baud_rate  = BAUD,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    /* Apply the serial format before routing the pins. Leave hardware flow
       control pins untouched because the shunt sends without handshaking. */
    ESP_ERROR_CHECK(uart_param_config(PORT, &config));
    ESP_ERROR_CHECK(uart_set_pin(PORT, tx, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    /* Allocate only receive storage because the application listens passively. */
    ESP_ERROR_CHECK(uart_driver_install(PORT, BUFFER, 0, 0, NULL, 0));
    /* Install the callback before task creation because the scheduler may
       run the receiver immediately when buffered bytes are available. */
    deliver = publish;
    /* Start after configuration so the task always sees a ready port. */
    if (xTaskCreate(receive, task_name, STACK, NULL, PRIORITY, NULL) != pdPASS) {
        /* Stop startup because no task exists to consume the receive buffer. */
        abort();
    }
}
