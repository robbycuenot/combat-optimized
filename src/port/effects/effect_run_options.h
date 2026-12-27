/* option effect_runs, one bit each: 1 effects after effects (effect_runs.h) */
#pragma once
#include "port/system/port.h"
#ifdef EFFECT_RUN_BITS
#define EFFECT_RUN(bit) (EFFECT_RUN_BITS & (bit))		/* for tests: the frozen game does not know the option */
#else
#define EFFECT_RUN(bit) (port_opt[O_effect_runs] & (bit))
#endif
