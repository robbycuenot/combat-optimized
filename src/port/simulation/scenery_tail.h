/* Once per step one actor looks through all objects in the clusters it can see (actor_perception_refresh): some 370, nine of ten of them scenery without anything attached, for which nothing is done.
   An object that enters a cluster goes to the front of the cluster's list, so the scenery, there since the level began, is the end of the list. Remembered for each cluster and list: the place in the
   list from which on there are only such objects (type scenery or higher: machines, controls, lights, sounds; no child, no next one). Up to there is walked as before, in the same order.
   A place stays good until such an object leaves a list or gets a child: search_lists grows then (cluster_partitions.c, object_connect in objects.c), also when the lists are made new. A loaded game: port_state_loaded.
   Skipped objects do not get the mark of this search: marks are only compared with the number of the search that runs, never with an old one. */
extern unsigned long search_lists; extern long port_state_loaded;
#ifndef SEARCH_CHECK
#define SEARCH_CHECK 0
#endif
#define SEARCH(option) (SEARCH_CHECK || port_opt[option])
#define SEARCH_PLAIN(o) ((o)->object.type >= _object_type_scenery && (o)->object.first_child_object_index == NONE && (o)->object.next_object_index == NONE)
#ifdef SEARCH_TAIL_CODE
#include "cluster_partitions.h"
#include "reference_lists.h"
static short search_tail[2][MAXIMUM_CLUSTERS_PER_STRUCTURE]; static unsigned long search_tail_lists = -1; static long search_tail_loaded;		/* 2 KB; -1: not known */
static __inline void search_tails_begin(void)
{
	if (search_tail_lists == search_lists && search_tail_loaded == port_state_loaded) return;
	search_tail_lists = search_lists; search_tail_loaded = port_state_loaded; memset(search_tail, -1, sizeof search_tail);
}
#endif
