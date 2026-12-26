#pragma once
/* scene6: less processor time for what is seen, lights, fog and the displays. Option scene6 is a sum of
   1 structure_visibility.c: a cluster is not gone into again when it and all behind it are known to be seen at least that far
   2 ground5_fog.h: which triangles are before the fog is known for a whole group, or kept from an earlier picture
   4 structure_visibility.c: portals in one line of the cache each (16 KB), the lists of surfaces fetched ahead
   8 prof.c: the page directories are not read whole in every picture
   0 is exactly as it was */
#include "prof.h"
#define SCENE6(bit) (port_opt[O_scene6] & (bit))
