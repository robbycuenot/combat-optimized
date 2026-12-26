/* Once per step one actor looks through all objects in the clusters it can see (actor_perception_refresh): some 370, nine of ten of them scenery without anything attached, for which nothing is done.
   An object that enters a cluster goes to the front of the cluster's list, so the scenery, there since the level began, is the end of the list. Remembered for each cluster and list: the place in the
   list from which on there are only such objects (type scenery or higher: machines, controls, lights, sounds; no child, no next one). Up to there is walked as before, in the same order.
   A place stays good until such an object leaves a list or gets a child: mind7_lists grows then (cluster_partitions.c, object_connect in objects.c), also when the lists are made new. A loaded game: port_state_loaded.
   Skipped objects do not get the mark of this search: marks are only compared with the number of the search that runs, never with an old one. */
extern unsigned long mind7_lists; extern long port_state_loaded;
#ifndef MIND7_CHECK
#define MIND7_CHECK 0
#endif
#define MIND7(option) (MIND7_CHECK || port_opt[option])
#define MIND7_PLAIN(o) ((o)->object.type >= _object_type_scenery && (o)->object.first_child_object_index == NONE && (o)->object.next_object_index == NONE)
#ifdef MIND7_TAIL_CODE
#include "cluster_partitions.h"
#include "reference_lists.h"
static short mind7_tail[2][MAXIMUM_CLUSTERS_PER_STRUCTURE]; static unsigned long mind7_tail_lists = -1; static long mind7_tail_loaded;		/* 2 KB; -1: not known */
static __inline void mind7_tails_begin(void)
{
	if (mind7_tail_lists == mind7_lists && mind7_tail_loaded == port_state_loaded) return;
	mind7_tail_lists = mind7_lists; mind7_tail_loaded = port_state_loaded; memset(mind7_tail, -1, sizeof mind7_tail);
}
#endif
