#pragma once
#include <stdint.h>
#include <stddef.h>

typedef struct {
    /* Volts converted from millivolts for the dashboard. */
    float voltage;
    /* Signed amperes converted from milliamperes to show discharge. */
    float current;
    /* Percent converted from tenths to show remaining charge. */
    float charge;
} ve_sample_t;

enum {
    /* Bound the entire text block to 1024 bytes to recover from missing endings. */
    VE_LIMIT = 1024,
};

typedef struct {
    /* Raw bytes retain delimiters and binary checksum for validation across reads. */
    uint8_t bytes[VE_LIMIT];
    /* Number of retained bytes identifies the next free position. */
    size_t length;
} ve_parser_t;

/* Feed size raw bytes from data in arrival order. Zero the parser once per stream
   and reuse it across reads so a split record can be completed by the next call.
   The parser copies bytes into its own storage, so the caller can reuse data
   immediately. Supply a non-null publish callback. It runs on the calling task
   once per complete, checksum-valid block containing V, I and SOC. A partial
   read can produce zero samples and a large read can produce several. */
void ve_feed(ve_parser_t *parser, const uint8_t *data, size_t size, void (*publish)(ve_sample_t));
/* Start the single VE.Direct receiver once during application startup.
   Pass the board GPIO numbers for rx (input from the shunt's transmitter)
   and tx (output toward the shunt's receiver). UART1 uses 19200 bits per
   second, eight data bits, no parity and one stop bit. The receiver only reads.

   Initialize the destination before calling this function because the new
   FreeRTOS task can deliver a sample before ve_start returns. Supply a non-null
   publish callback that remains valid for the life of the task. It receives
   each validated sample by value on the UART task. Copy the sample promptly
   and return without waiting for display work so incoming bytes keep draining.

   Startup returns after creating the task without waiting for a shunt reading.
   A UART setup or task creation failure aborts startup because the receiver
   cannot operate with a partially configured port. */
void ve_start(int rx, int tx, void (*publish)(ve_sample_t));
