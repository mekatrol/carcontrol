#pragma once
#include <stdbool.h>

enum {
  /* Bit zero identifies A even when B is also closed. */
  SWITCH_A = 1,
  /* Bit one identifies B independently of A. */
  SWITCH_B = 2,
  /* Bit two identifies the 10 kΩ branch on GPIO16. */
  SWITCH_C_CLOSED = 4,
  /* Bit three identifies the 4.7 kΩ branch on GPIO16 independently of C. */
  SWITCH_D_CLOSED = 8,
};

/* Supply writable mask and mv pointers for a nonblocking display poll.
   Returns mask readiness and always writes two millivolt readings in GPIO15, GPIO16 order.
   Supply space for both integers. Each is -1 until its first valid sample. */
bool switches_snapshot(unsigned *mask, int *mv);

/* Call once during S3 startup to launch the GPIO15 and GPIO16 reader. Returns after
   task creation. Startup errors abort because input would be unavailable. */
void switches_start(void);

/* Read the latest stable closure mask from any task without blocking.
   Zero means all open. Returns false until both inputs stabilize
   and leaves mask untouched. Supply writable unsigned storage for mask. */
bool switches_read(unsigned *mask);
