#include "vedirect.h"
#include <assert.h>
#include <string.h>

/* Count publications to detect partial or duplicate samples. */
static int received;

/* Verify that sample contains the synthetic frame's converted measurements.
   Assert the expected voltage, signed current and charge before incrementing
   received so the test can detect both incorrect values and duplicate calls. */
static void check(ve_sample_t sample) {
    /* Compare converted units against the synthetic discharge reading. */
    assert(sample.voltage == 12.5f && sample.current == -1.25f && sample.charge == 75.5f);
    received++;
}

/* Run the host parser checks without a serial device. Construct a valid
   binary checksum, exercise all split positions and inject corrupt and
   oversized input to verify recovery. Failed assertions terminate the test.
   Reaching the end returns success to the host process. */
int main(void) {
    /* Reserve the string terminator for the binary checksum byte. */
    uint8_t frame[] = "\r\nV\t12500\r\nI\t-1250\r\nSOC\t755\r\nChecksum\t";
    for (size_t i = 0; i < sizeof frame - 1; i++) {
        frame[sizeof frame - 1] -= frame[i];
    }
    /* Exercise every possible split including the final byte. */
    ve_parser_t parser = { 0 };
    for (size_t split = 0; split <= sizeof frame; split++) {
        received = 0;
        ve_feed(&parser, frame, split, check);
        ve_feed(&parser, frame + split, sizeof frame - split, check);
        assert(received == 1);
    }
    /* Reject corruption and an oversized block before accepting fresh data. */
    frame[0]++;
    ve_feed(&parser, frame, sizeof frame, check);
    frame[0]--;
    uint8_t excess[VE_LIMIT + 1] = { 0 };
    ve_feed(&parser, excess, sizeof excess, check);
    ve_feed(&parser, frame, sizeof frame, check);
    assert(received == 1);
    ve_feed(&parser, frame, sizeof frame, check);
    assert(received == 2);
}
