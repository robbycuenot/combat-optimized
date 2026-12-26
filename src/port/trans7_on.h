/* option trans7, one bit each: 1 effects after effects (trans7_effects.h) */
#pragma once
#include "prof.h"
#ifdef TRANS7_BITS
#define TRANS7(bit) (TRANS7_BITS & (bit))		/* for tests: the frozen game does not know the option */
#else
#define TRANS7(bit) (port_opt[O_trans7] & (bit))
#endif
