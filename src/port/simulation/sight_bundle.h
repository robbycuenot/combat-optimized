/* "does this character see the player": the four lines of ai_test_line_of_sight, mode 2 (to the head, and to three points .1 beside and below it), answered by one walk where they are all free.
   port_walk_bundle (port/collision/sight_bundle.h) says that no line meets the level and which leaves they can come to. Then only the vehicles, scenery and machines in those clusters are left: whichever has its sphere
   within .2 of the first line is tested with each of the four, by the same functions as before. If one of them is hit, or anything is unclear, the lines are drawn one by one as before.
   Only the answer "all free" is given here, so nothing else can change. Included by ai.c, behind line_of_sight.h */
int port_walk_bundle(real_point3d const *point, real_vector3d const *vector, real_vector3d const *beside, float wide, float length, int two_sided_stops, long *leaves);
enum { BUNDLE_ROOM = 96 };
#ifndef BUNDLE_NOTE
#define BUNDLE_NOTE(n)		/* for a test */
#endif
#define SIGHT_FULL_FLAGS(ignore_vehicles) (FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_objects_bit) | \
	_collision_test_objects_sight_blocking_flags & ~((ignore_vehicles) ? FLAG(_collision_test_objects_vehicles_bit) : 0) | FLAG(_collision_test_ignore_two_sided_surfaces_bit))
enum { SIGHT_WALL_FLAGS = FLAG(_collision_bsp_test_front_facing_surfaces_bit) | FLAG(_collision_bsp_test_back_facing_surfaces_bit) | FLAG(_collision_bsp_test_ignore_two_sided_surfaces_bit) };
static __attribute__((noinline)) boolean sight_bundle(real_point3d const *p0, real_point3d const *p1, long ignore_object_index, boolean ignore_vehicles)
{
	long leaves[BUNDLE_ROOM], last = NONE, seen[SIGHT_SEEN]; real_point3d from[4]; real_vector3d vector[4], beside; struct nearby_line line; real length = distance3d(p0, p1); int const briefs = SIGHT_BRIEFS; int count, seen_count = 0, i, k; boolean clear = TRUE;
	struct object_header_datum const *headers = (struct object_header_datum const *)object_header_data->data; struct structure_bsp const *structure = global_structure_bsp_get();
	unsigned long const flags = SIGHT_FULL_FLAGS(ignore_vehicles);

	/* farther out or longer than this rounding is not looked into */
	if (!(length > .01f && length < 100.f && fabs(p0->x) < 1000.f && fabs(p0->y) < 1000.f && fabs(p0->z) < 1000.f) || !nearby_packs_ready()) return FALSE;
	/* as in ai_test_line_of_sight */
	set_real_vector3d(&beside, p0->y - p1->y, p1->x - p0->x, 0.f);
	if (normalize3d(&beside) == 0.f) return FALSE;
	from[0] = *p0; point_from_line3d(p1, &beside, 0.1f, &from[1]); point_from_line3d(p1, &beside, -0.1f, &from[2]); point_from_line3d(p1, global_down3d, 0.1f, &from[3]);
	vector_from_points3d(p0, p1, &vector[0]); for (k = 1; k < 4; k++) vector_from_points3d(&from[k], p0, &vector[k]);
	if (!(count = port_walk_bundle(p0, &vector[0], &beside, .1f, length, 0, leaves))) return FALSE;

	nearby_line_new(&line, p0, &vector[0]);
	structure_cluster_marker_begin();
	for (i = 0; i < count && clear; i++)
	{
		long const cluster_index = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaves[i], struct structure_leaf)->cluster_index; int at;

		if (cluster_index == last && i) continue;
		if (cluster_index == NONE) { clear = FALSE; break; }
		if (!structure_cluster_mark(cluster_index)) continue;
		last = cluster_index;
		for (at = briefs ? sight_skip(nearby_last[cluster_index]) : nearby_last[cluster_index]; clear && at >= 0; )
		{
			struct nearby_block const *b = &nearby_blocks[at]; int mask;

			at = briefs ? sight_skip(b->older) : b->older; nearby_fetch_block(at);
			for (mask = nearby_block_line_wide(b, &line, .2f) & b->live; mask && clear; mask &= mask - 1)
			{
				long const object_index = b->index[__builtin_ctz(mask)];

				if (!TEST_FLAG(SIGHT_SOLID, headers[DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index)].type)) continue;
				for (k = 0; k < seen_count && seen[k] != object_index; k++) ;
				if (k < seen_count) continue;
				if (seen_count < SIGHT_SEEN) seen[seen_count++] = object_index;
				for (k = 0; k < 4 && clear; k++) { real t = 1.f; if (sight_object(object_index, flags, SIGHT_WALL_FLAGS, &from[k], &vector[k], ignore_object_index, &t)) clear = FALSE; }
			}
		}
	}
	structure_cluster_marker_end();
	return clear;
}
/* ai_test_line_of_sight without test_line_of_fire. before: what the answer was the last time, only to choose what is tried first */
short port_line_of_sight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index, short mode, long ignore_object_index, boolean ignore_vehicles, short before)
{
	int const bundle = mode == 2 && port_opt[O_sight_bundle] && before != _ai_line_of_sight_occluded; short first;

	if (bundle && sight_phase && SIGHT(O_line_of_sight) && SEARCH(O_packed_sight_spheres) && NEARBY_PACKS)
	{
		if (p0_cluster_index != NONE && p1_cluster_index != NONE && !scenario_test_pvs(p0_cluster_index, p1_cluster_index)) return _ai_line_of_sight_obstructed;
		if (before == _ai_line_of_sight_clear)
		{
			BUNDLE_NOTE(0);
			if (sight_bundle(p0, p1, ignore_object_index, ignore_vehicles)) { BUNDLE_NOTE(1); return _ai_line_of_sight_clear; }
		}
		else
		{	/* most likely the first line meets something again: then that is the answer */
			first = ai_test_line_of_sight(p0, NONE, p1, NONE, 0, FALSE, ignore_object_index, ignore_vehicles);
			if (first != _ai_line_of_sight_clear) return first;
			BUNDLE_NOTE(0);
			if (sight_bundle(p0, p1, ignore_object_index, ignore_vehicles)) { BUNDLE_NOTE(1); return _ai_line_of_sight_clear; }
		}
	}
	return ai_test_line_of_sight(p0, p0_cluster_index, p1, p1_cluster_index, mode, FALSE, ignore_object_index, ignore_vehicles);
}
