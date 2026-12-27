/* option model_sending, one bit each (0: as before): 1 constants for corner programs in one pass, 2 texture state, 4 level data is only asked for, not waited for (it lies in 4 MB pages, option large: the processor nearly always knows the page).
   All of them send the same commands */
#pragma once
#include "port/system/port.h"
#ifdef MODEL_SEND_BITS
#define MODEL_SEND(bit) (MODEL_SEND_BITS & (bit))		/* for tests: the frozen game does not know the option */
#else
#define MODEL_SEND(bit) (port_opt[O_model_sending] & (bit))
#endif
