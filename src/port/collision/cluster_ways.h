/* which clusters does a sphere reach: for every way out of a cluster the game read the cluster, its list of portals, and two lines of each portal, nearly always to find it too far away. Here everything
   that decides that stands in one row per cluster: 20 bytes for each portal, in the order of the cluster's list. Made when the level (or another part of it) is first used; numbers only, no addresses. */
#include "port/system/port.h"
#ifndef PORT_OFFCHECK
#define PORT_OFFCHECK 0
#endif
struct port_way { real_point3d centroid; float radius; short portal, next; };
enum { PORT_WAYS = 640 };
static struct port_way port_ways[PORT_WAYS] __attribute__((aligned(32))); static unsigned short port_way_first[MAXIMUM_CLUSTERS_PER_STRUCTURE + 1]; static unsigned long port_ways_level; static int port_ways_ready;
void port_ways_forget(void) { port_ways_level = 0; port_ways_ready = 0; }
static __attribute__((noinline)) void port_ways_make(struct structure_bsp const *s, unsigned long level)
{
	long c, i; int n = 0;

	port_ways_level = level; port_ways_ready = 0;
	if (s->clusters.count > MAXIMUM_CLUSTERS_PER_STRUCTURE) return;
	for (c = 0; c < s->clusters.count; c++)
	{
		struct structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&s->clusters, c, struct structure_cluster);

		port_way_first[c] = n;
		for (i = 0; i < cluster->portal_indices.count; i++)
		{
			short portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, i, short); struct cluster_portal const *p = TAG_BLOCK_GET_ELEMENT(&s->cluster_portals, portal_index, struct cluster_portal); struct port_way *w = &port_ways[n];

			if (n == PORT_WAYS || (unsigned long)portal_index >= (unsigned long)s->cluster_portals.count) return;
			w->centroid = p->centroid; w->radius = p->bounding_radius; w->portal = portal_index; w->next = p->cluster_indices[0] == c ? p->cluster_indices[1] : p->cluster_indices[0]; n++;
			if ((unsigned)w->next >= (unsigned)s->clusters.count) return;
		}
	}
	port_way_first[c] = n; port_ways_ready = 1;
}
static __forceinline int port_ways_use(void)
{
	struct structure_bsp const *s = global_structure_bsp_get();
	unsigned long level = (unsigned long)s->cluster_portals.address ^ (unsigned long)s->clusters.address * 5 ^ s->cluster_portals.count * 2654435761ul ^ s->clusters.count * 40503ul ^ s->surfaces.count * 2246822519ul;

	if (level != port_ways_level) port_ways_make(s, level);
	return port_ways_ready;
}
/* structure_clusters_in_sphere_recursive */
static short port_ways_in_sphere(struct structure_bsp *structure, short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices)
{
	short intersected_count = 1; struct port_way const *w = &port_ways[port_way_first[cluster_index]], *end = &port_ways[port_way_first[cluster_index + 1]]; long const marker = structure_globals.cluster_marker;

	if (maximum_count-- > 0) *intersected_indices++ = cluster_index;
	structure_globals.cluster_magic_numbers[cluster_index] = marker;
	for (; w < end; w++)
	{
		if (!(distance_squared3d(position, &w->centroid) < (radius + w->radius) * (radius + w->radius))) continue;		/* the first test of sphere_intersects_cluster_portal */
		if (structure_globals.cluster_magic_numbers[w->next] != marker && sphere_intersects_cluster_portal(structure, w->portal, position, radius))
		{
			short count = port_ways_in_sphere(structure, w->next, position, radius, maximum_count, intersected_indices);

			intersected_count += count; maximum_count -= count; intersected_indices += count;
		}
	}
	return intersected_count;
}
