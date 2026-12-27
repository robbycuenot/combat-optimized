#pragma once
/* scene_savings: less processor time for what is seen, lights, fog and the displays. Option scene_savings is a sum of
   1 structure_visibility.c: a cluster is not gone into again when it and all behind it are known to be seen at least that far
   2 fog_pass.h: which triangles are before the fog is known for a whole group, or kept from an earlier picture
   4 structure_visibility.c: portals in one line of the cache each (16 KB), the lists of surfaces fetched ahead
   8 frame.c: the page directories are not read whole in every picture
   0 is exactly as it was */
#include "port/system/port.h"
#define SCENE(bit) (port_opt[O_scene_savings] & (bit))
