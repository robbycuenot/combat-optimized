/* option draw6, one bit each: 1 corner programs are jumped to instead of copied (draw6_programs.h), 2 where corners lie from a small table (draw6_places.h),
   4 "no point light" is not sent again while the chip still has it */
#pragma once
#include "prof.h"
#ifdef DRAW6_BITS
#define DRAW6(bit) (DRAW6_BITS & (bit))		/* for tests: the frozen game does not know the option */
#else
#define DRAW6(bit) (port_opt[O_draw6] & (bit))
#endif
