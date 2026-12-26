/* the targets of the aim assist, once per picture. The search went out from the camera's cluster through all portals in the cone, collected every object of every cluster reached (hundreds, nearly all of them
   scenery), and looked at each. But port_aim_possible (aim_assist.c) has already asked every biped of the map with the same tests: whoever passed them is a target if the search would have come to it. The
   search comes to an object if the topmost of its parents is in the lists of a cluster that is reached, and every parent on the way passes the tests of find_aim_assist_targets_recursive.
   So: the targets in the order of compare_targets (no two are equal in it), and for each: is the line to it free, and would the search have come to it (mostly it is in the camera's own cluster).
   Nothing is kept from one call to the next. */
#include "cluster_partitions.h"
#include "reference_lists.h"
extern struct cluster_partition collideable_object_cluster_partition; extern long global_object_marker;
#ifdef AIM7_TEST
static struct { long calls, targets, inside, walked, steps, sights, clear, parents, more; } aim7_did;
#define AIM7_DID(what) (aim7_did.what++)
#else
#define AIM7_DID(what) ((void)0)
#endif
struct aim7_walk { real_point3d const *position; real_vector3d const *direction; real distance, sine, cosine; unsigned long reached[MAXIMUM_CLUSTERS_PER_STRUCTURE / 32]; int depth; short stack[MAXIMUM_CLUSTERS_PER_STRUCTURE]; };

static __inline boolean aim7_in_reached(struct aim7_walk const *w, long first)		/* is a cluster of this list reached */
{
	struct data_reference const *references = (struct data_reference const *)collideable_object_cluster_partition.cluster_reference_data->data;

	while (first != NONE)
	{
		struct data_reference const *r = &references[DATUM_INDEX_TO_ABSOLUTE_INDEX(first)];

		if (w->reached[r->datum_index >> 5] >> (r->datum_index & 31) & 1) return TRUE;
		first = r->next_reference_index;
	}
	return FALSE;
}
/* structure_clusters_in_cone, in pieces: one cluster's portals at a time, until one of the wanted clusters is reached. (Which clusters are reached does not depend on the order) */
static __attribute__((noinline)) boolean aim7_walk_to(struct aim7_walk *w, long first)
{
	struct structure_bsp *structure = global_structure_bsp_get();

	AIM7_DID(walked);
	while (w->depth > 0)
	{
		short index = w->stack[--w->depth]; struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, index, struct structure_cluster); boolean more = FALSE; long i;

		AIM7_DID(steps);
		for (i = 0; i < cluster->portal_indices.count; i++)
		{
			struct cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, i, short), struct cluster_portal);
			short next = portal->cluster_indices[0] == index ? portal->cluster_indices[1] : portal->cluster_indices[0];

			if (i + 2 < cluster->portal_indices.count) { struct cluster_portal const *p = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, i + 2, short), struct cluster_portal); __builtin_prefetch(p); __builtin_prefetch(&p->bounding_radius); }
			if (!(w->reached[next >> 5] >> (next & 31) & 1) && sphere_intersects_cone3d(&portal->centroid, portal->bounding_radius, w->position, w->direction, w->distance, w->sine, w->cosine))
			{
				w->reached[next >> 5] |= 1ul << (next & 31); w->stack[w->depth++] = next; more = TRUE;
			}
		}
		if (more && aim7_in_reached(w, first)) return TRUE;
	}
	return FALSE;
}
static boolean aim7_comes_to(struct aim7_walk *w, long object_index)
{
	struct object_datum const *object = object_get(object_index);

	while (object->object.parent_object_index != NONE)
	{
		struct object_datum const *parent = object_get(object->object.parent_object_index); long child = parent->object.first_child_object_index;

		AIM7_DID(parents);
		if (!TEST_FLAG(_object_mask_unit, parent->object.type) || TEST_FLAG(parent->object.flags, _object_invisible_bit) || !(((struct unit_datum const *)parent)->unit.active_camouflage < 1.f) ||
			!sphere_intersects_cone3d(&parent->object.bounding_sphere_center, parent->object.bounding_sphere_radius, w->position, w->direction, w->distance, w->sine, w->cosine)) return FALSE;
		while (child != NONE && child != object_index) child = object_get(child)->object.next_object_index;
		if (child == NONE) return FALSE;
		object_index = object->object.parent_object_index; object = parent;
	}
	if (!TEST_FLAG(object->object.flags, _object_has_collision_model_bit)) return FALSE;		/* it is in the other lists */
	if (aim7_in_reached(w, object->object.first_cluster_reference_index)) { AIM7_DID(inside); return TRUE; }
	return aim7_walk_to(w, object->object.first_cluster_reference_index);
}
/* aim_assist; -1: too many, search as before */
static __attribute__((noinline)) int aim7_find(struct aim_assist_parameters const *parameters, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, struct aim_assist_target *target)
{
	struct aim_assist_target targets[AIM7_TARGETS]; struct aim7_walk w; real angle = MAX(parameters->autoaim_angle, parameters->magnetism_angle); int i, best, count = 0; long leaf_index; short cluster_index;

	if (!port_aim_possible(parameters, position, direction, ignore_object_index, ignore_team_index, targets, &count)) return FALSE;
	if (count < 0) return -1;
	if ((leaf_index = scenario_leaf_index_from_point(position)) == NONE) return FALSE;
	if ((cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, leaf_index & LONG_MAX, struct structure_leaf)->cluster_index) == NONE) return FALSE;

	global_object_marker++; structure_cluster_marker_begin(); structure_cluster_marker_end();		/* as after the search: the numbers of later marks stay the same */
	w.position = position; w.direction = direction; w.distance = MAX(parameters->autoaim_distance, parameters->magnetism_distance); w.sine = sine(angle); w.cosine = cosine(angle);
	memset(w.reached, 0, sizeof w.reached); w.reached[cluster_index >> 5] = 1ul << (cluster_index & 31); w.stack[0] = cluster_index; w.depth = 1;
	AIM7_DID(calls); if (count > 1) AIM7_DID(more);
	for (; count > 0; targets[best] = targets[--count])
	{
		for (best = 0, i = 1; i < count; i++) if (compare_targets(&targets[i], &targets[best]) < 0) best = i;
		AIM7_DID(targets);
		AIM7_DID(sights);
		if (aim_assist_clear_line_of_sight(position, &targets[best].position, ignore_object_index, targets[best].object_index) && aim7_comes_to(&w, targets[best].object_index)) { *target = targets[best]; AIM7_DID(clear); return TRUE; }
	}
	return FALSE;
}
