#include "vedirect.h"
#include <stdlib.h>
#include <string.h>

/* The checksum label and tab precede exactly one arbitrary byte. */
static const char ending[] = "\r\nChecksum\t";
/* Each text record begins with carriage return and line feed for synchronization. */
static const char prefix[] = "\r\n";
/* Match V followed by a tab so other voltage labels cannot replace battery voltage. */
static const char voltage[] = "V\t";
/* Match I followed by a tab to isolate the signed battery current. */
static const char current[] = "I\t";
/* Match SOC followed by a tab to identify charge in tenths of a percent. */
static const char charge[] = "SOC\t";
/* Allow only decimal digits and a minus sign so strtol cannot accept whitespace or a plus sign. */
static const char numeric_characters[] = "-0123456789";

enum {
    /* Decimal notation preserves the signed integer measurements. */
    DECIMAL = 10,
    /* Both electrical measurements use thousandths of the display unit. */
    MILLI = 1000,
    /* Charge uses tenths of one percent. */
    TENTHS = 10,
    /* Full charge is 100 percent expressed in tenths. */
    FULL = 1000,
};

/* Validate one complete block in parser and call publish with a converted
   sample only if all required fields are valid and unique. Check the byte
   sum before modifying the buffer, then terminate records in place to
   isolate numeric text. Return silently on invalid input. The caller discards
   the block after this call because its original bytes are no longer intact. */
static void decode(ve_parser_t *parser, void (*publish)(ve_sample_t)) {
    /* Sum every byte modulo 256 so a valid checksum cancels the payload. */
    uint8_t sum = 0;
    for (size_t i = 0; i < parser->length; i++) {
        sum += parser->bytes[i];
    }
    if (sum || memcmp(parser->bytes, prefix, sizeof prefix - 1)) {
        return;
    }

    /* Terminate before the checksum record to isolate text from binary data. */
    char  *text = (char *)parser->bytes;
    size_t end  = parser->length - sizeof ending;
    text[end]   = '\0';
    if (memchr(text, '\0', end)) {
        return;
    }

    /* Require each field in this block so old readings cannot leak into a sample. */
    /* Use matching indices for output, label and divisor so each measurement
       is converted directly into the units expected by the dashboard. */
    ve_sample_t sample;
    float      *fields[] = { &sample.voltage, &sample.current, &sample.charge };
    const char *labels[] = { voltage, current, charge };
    const float scales[] = { MILLI, MILLI, TENTHS };
    enum {
        /* Voltage index selects the millivolt conversion. */
        V,
        /* Current index allows negative discharge readings. */
        I,
        /* Charge index selects percentage bounds. */
        SOC,
        /* Three required fields determine the complete bit mask. */
        COUNT,
    };
    /* Start with no fields present and skip the initial CRLF to reach the
       first label. Each field sets one bit so duplicates can be detected. */
    int   found = 0;
    char *line  = text + sizeof prefix - 1;
    while (line < text + end) {
        /* Limit numeric conversion to one record and skip unrelated metadata. */
        char *next = strstr(line, prefix);
        if (next) {
            *next = '\0';
        }
        for (int field = V; field < COUNT; field++) {
            /* Include the tab in the comparison to require an exact label. */
            size_t length = strlen(labels[field]);
            if (strncmp(line, labels[field], length)) {
                continue;
            }
            /* Reject duplicate, malformed or out-of-range values before publishing. */
            char *value = line + length;
            char *tail;
            long  number = strtol(value, &tail, DECIMAL);
            if (value == tail || *tail || strspn(value, numeric_characters) != strlen(value) || number <= INT32_MIN || number >= INT32_MAX || (field != I && number < 0) || (field == SOC && number > FULL) || (found & (1 << field))) {
                return;
            }
            /* Mark the field only after conversion so every set bit identifies
               an initialized member of the sample. */
            *fields[field] = number / scales[field];
            found |= 1 << field;
        }
        /* The last record ends at the removed checksum label. Otherwise skip
           both delimiter bytes to reach the next label. */
        if (!next) {
            break;
        }
        line = next + sizeof prefix - 1;
    }
    /* Publish once only when all three measurements passed validation. */
    if (found == (1 << COUNT) - 1) {
        publish(sample);
    }
}

/* Append size bytes from data to the persistent parser in arrival order.
   Keep incomplete records across reads and discard oversized input to bound
   storage. Detect the checksum trailer before decoding so binary checksum
   values cannot be mistaken for text. Invoke publish synchronously for each
   valid sample and reset the buffer after every complete block. */
void ve_feed(ve_parser_t *parser, const uint8_t *data, size_t size, void (*publish)(ve_sample_t)) {
    /* Append bytes in order so a delimiter split across reads remains intact. */
    for (size_t i = 0; i < size; i++) {
        if (parser->length == VE_LIMIT) {
            /* Discard oversized input to keep the next block within storage. */
            parser->length = 0;
        }
        parser->bytes[parser->length++] = data[i];
        /* The label array includes a string terminator. Count that position
           as the binary checksum byte but compare only the preceding label
           so every checksum value, including newline and zero, is accepted. */
        if (parser->length >= sizeof ending && !memcmp(parser->bytes + parser->length - sizeof ending, ending, sizeof ending - 1)) {
            /* Every trailer establishes a fresh boundary even after corruption. */
            decode(parser, publish);
            parser->length = 0;
        }
    }
}
