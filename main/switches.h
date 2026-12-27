#pragma once
#include <stdbool.h>

enum {
  /* Bit zero identifies A even when B is also closed. */
  SWITCH_A = 1,
  /* Bit one identifies B independently of A. */
  SWITCH_B = 2,
  /* Bit two identifies the independent GPIO33 contact. */
  SWITCH_C_CLOSED = 4,
};

/* Call once during S3 startup to launch the GPIO15 and GPIO33 reader. Returns after
   task creation. Startup errors abort because input would be unavailable. */
void switches_start(void);

/* Read the latest stable closure mask from any task without blocking.
   Zero means all open. Returns false until both inputs stabilize
   and leaves mask untouched. Supply writable unsigned storage for mask. */
bool switches_read(unsigned *mask);
