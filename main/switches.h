#pragma once
#include <stdbool.h>

enum {
	/* Bit zero identifies switch 1 even when switch 2 is also closed. */
	SWITCH_WHITE = 1,
	/* Bit one identifies switch 2 independently of switch 1. */
	SWITCH_RED = 2,
};


/* Call once during S3 startup to launch the GPIO15 and GPIO16 reader. Returns after
   task creation. Startup errors abort because input would be unavailable. */
void switches_start(void);

/* Read the latest stable closure mask from any task without blocking.
   Zero means all open. Returns false until both inputs stabilize
   and leaves mask untouched. Supply writable unsigned storage for mask. */
bool switches_read(unsigned *mask);
