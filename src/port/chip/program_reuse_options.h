/* option program_reuse, one bit each: 1 corner programs are jumped to instead of copied (kept_programs.h), 2 where corners lie from a small table (corner_places.h),
   4 "no point light" is not sent again while the chip still has it */
#pragma once
#include "port/system/port.h"
#ifdef REUSE_BITS
#define REUSE(bit) (REUSE_BITS & (bit))		/* for tests: the frozen game does not know the option */
#else
#define REUSE(bit) (port_opt[O_program_reuse] & (bit))
#endif
