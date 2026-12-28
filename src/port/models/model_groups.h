/* Option model_groups: the same work in another order. Everything an object needs before it is drawn (its size, its light, whether it is behind the level, its list of parts) and the drawing
   together are 18 KB of code, a little more than the processor's first cache for code holds, and they followed one another for every single model: nearly every line of code had to come from
   the second cache again, 78000 times in a picture. Now a group of models is looked up first and then drawn, in the same order, so the commands for the chip are the same.
   What must not be mixed with waiting models calls model_groups_draw() first: widgets, a new entry in the table of kept lights (it may take the place of one that a waiting model
   points to), a new list of parts. */
#pragma once
#include "port/system/port.h"
#define MODEL_GROUPS port_opt[O_model_groups]
#define MODEL_GROUP 16
extern int model_groups_open, model_groups_waiting;	/* models may wait; how many do */
void model_groups_draw_all(void);
static __inline void model_groups_draw(void) { if (model_groups_waiting) model_groups_draw_all(); }
