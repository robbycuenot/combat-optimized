/* "is there a wall or a thing between two points": the lines of the soldiers' eyes (ai.c) and of the sounds (game_sound.c). Only whether and how near something is hit is wanted, not what.
   collision_test_vector looks for each line through the lists of all objects in the clusters it crosses: 20 to 60 objects, nearly all of them scenery that never moves, each three or four lines of
   memory in different places. While soldiers think, and while a picture's sounds are made, no scenery moves: there a cluster's list is read once and the spheres are kept side by side, four in a
   row. Anything that is not scenery passes the first test always and is looked at where it is.
   mind6_phase: not 0 while such a stretch lasts, another number for each. mind6_partition: grows when an object enters or leaves a cluster (cluster_partitions.c): then all lists are read again.
   The order of the objects does not matter: the smallest t wins. Outside of the stretches, or without room: collision_test_vector as before. */
#ifndef MIND6_CHECK
#define MIND6_CHECK 0
#endif
#define MIND6(option) (MIND6_CHECK || port_opt[option])
#define MIND6_IS(op, a, b) ({ __m128 r_ = (a); __asm__("cmp" op "ps %1, %0" : "+x"(r_) : "xm"((__m128)(b))); r_; })
#define MIND6_AND(a, b) ({ __m128 r_ = (a); __asm__("andps %1, %0" : "+x"(r_) : "xm"((__m128)(b))); r_; })
#define MIND6_OR(a, b) ({ __m128 r_ = (a); __asm__("orps %1, %0" : "+x"(r_) : "xm"((__m128)(b))); r_; })
#define MIND6_BITS(a) ({ int r_; __asm__("movmskps %1, %0" : "=r"(r_) : "x"((__m128)(a))); r_; })
extern unsigned long mind6_phase, mind6_partition;
void mind6_begin(void); void mind6_end(void);
/* hit? *t: how far. distance: 0: only the answer is wanted, *t is not set. Else a hit nearer than 1 is as good as any nearer one: *t may then be larger than the true one, but *t * distance < 1 */
boolean mind6_line(unsigned long flags, real_point3d const *point, real_vector3d const *vector, long ignore_object_index, real distance, real *t);

#ifdef MIND6_SOLID_CODE
#include <xmmintrin.h>
#include "cluster_partitions.h"
#include "reference_lists.h"
#include "structure_bsp_definitions.h"
#include "structures.h"
#include "collision_bsp.h"
#include "collision_models.h"
#include "breakable_surfaces.h"
#include "fog_definitions.h"
#include "step6_packs.h"
#include "mind7_tail.h"
extern struct cluster_partition collideable_object_cluster_partition;
enum { MIND6_ROWS = 160, MIND6_SEEN = 24, MIND6_SOLID = FLAG(_object_type_vehicle) | FLAG(_object_type_scenery) | FLAG(_object_type_machine),
	MIND6_FLAGS = FLAG(_collision_test_objects_vehicles_bit) | FLAG(_collision_test_objects_scenery_bit) | FLAG(_collision_test_objects_machines_bit) };
struct mind6_row { float x[4], y[4], z[4], r[4]; long index[4]; };		/* free places: a sphere nothing can touch */
static struct mind6_row mind6_rows[MIND6_ROWS] __attribute__((aligned(16)));
static struct { unsigned long mark; short first, count; } mind6_lists[MAXIMUM_CLUSTERS_PER_STRUCTURE];
static unsigned long mind6_mark, mind6_mark_partition, mind6_mark_phase, mind6_stretch; static int mind6_used;
unsigned long mind6_phase;

void mind6_begin(void) { if (!++mind6_stretch) mind6_stretch = 1; mind6_phase = mind6_stretch; }
void mind6_end(void) { mind6_phase = 0; }

static __attribute__((noinline)) int mind6_read(long cluster_index)
{
	struct data_reference const *references = (struct data_reference const *)collideable_object_cluster_partition.data_reference_data->data;
	struct object_header_datum const *headers = (struct object_header_datum const *)object_header_data->data;
	long next = collideable_object_cluster_partition.cluster_first_data_references[cluster_index]; int first = mind6_used, n = 0, i, k;

	while (next != NONE)
	{
		long index[16];

		for (k = 0; k < 16 && next != NONE; k++)
		{
			struct data_reference const *r = &references[DATUM_INDEX_TO_ABSOLUTE_INDEX(next)];

			next = r->next_reference_index; index[k] = r->datum_index;
			_mm_prefetch((char const *)&headers[DATUM_INDEX_TO_ABSOLUTE_INDEX(index[k])].datum, _MM_HINT_T0);
		}
		for (i = 0; i < k; i++)
		{
			char const *o = (char const *)&headers[DATUM_INDEX_TO_ABSOLUTE_INDEX(index[i])].datum->object.bounding_sphere_center;

			_mm_prefetch(o, _MM_HINT_T0); _mm_prefetch(o + 24, _MM_HINT_T0);
		}
		for (i = 0; i < k; i++)
		{
			struct object_datum const *o = headers[DATUM_INDEX_TO_ABSOLUTE_INDEX(index[i])].datum; struct mind6_row *row; int q = n & 3;

			if (!TEST_FLAG(MIND6_SOLID, o->object.type)) continue;
			if (first + (n >> 2) >= MIND6_ROWS) return FALSE;
			row = &mind6_rows[first + (n >> 2)]; n++;
			if (!q) { int e; for (e = 0; e < 4; e++) { row->x[e] = row->y[e] = row->z[e] = 1e15f; row->r[e] = 0.f; row->index[e] = NONE; } }
			row->index[q] = index[i];
			if (o->object.type == _object_type_scenery)
			{
				row->x[q] = o->object.bounding_sphere_center.x; row->y[q] = o->object.bounding_sphere_center.y; row->z[q] = o->object.bounding_sphere_center.z; row->r[q] = o->object.bounding_sphere_radius;
			}
			else { row->x[q] = row->y[q] = row->z[q] = 0.f; row->r[q] = 1e15f; }
		}
	}
	mind6_lists[cluster_index].first = first; mind6_lists[cluster_index].count = n + 3 >> 2; mind6_lists[cluster_index].mark = mind6_mark; mind6_used = first + (n + 3 >> 2);
	return TRUE;
}
/* object_test_vector (collisions.c), only the distance. MIND6_BOXES 1: with the boxes of level4_model.h (same answers, a third of the walks); needs in collisions.c, after object_test_vector:
   boolean port_model_line(struct collision_model_instance const *i, unsigned long f, real_point3d const *p, real_vector3d const *v, struct collision_model_test_vector_result *r) { return port_model_test_vector(i, f, p, v, r); } */
#ifndef MIND6_BOXES
#define MIND6_BOXES 1
#endif
#if MIND6_BOXES
boolean port_model_line(struct collision_model_instance const *instance, unsigned long flags, real_point3d const *point, real_vector3d const *vector, struct collision_model_test_vector_result *result);
#else
#define port_model_line collision_model_test_vector
#endif
static boolean mind6_object(long object_index, unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, long ignore_object_index, real *t)
{
	boolean hit = FALSE;

	do
	{
		struct object_datum *object = object_get(object_index);

		if (object_index != ignore_object_index && !TEST_FLAG(object->object.flags, _object_invisible_bit) && TEST_FLAG(flags, _collision_test_objects_first_type_bit + object->object.type) &&
			fast_vector_intersects_sphere(point, vector, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius))
		{
			struct collision_model_instance instance; struct collision_model_test_vector_result result;

			if (collision_model_instance_new(&instance, object_index) && port_model_line(&instance, bsp_flags, point, vector, &result) && *t > result.bsp_result.t) { *t = result.bsp_result.t; hit = TRUE; }
			if (object->object.first_child_object_index != NONE && mind6_object(object->object.first_child_object_index, flags, bsp_flags, point, vector, ignore_object_index, t)) hit = TRUE;
		}
		object_index = object->object.next_object_index;
	}
	while (object_index != NONE);
	return hit;
}
boolean mind6_line(unsigned long flags, real_point3d const *point, real_vector3d const *vector, long ignore_object_index, real distance, real *t_reference)
{
	struct structure_bsp *structure = global_structure_bsp_get(); struct collision_bsp_test_vector_result result; unsigned long bsp_flags = 0; boolean hit = FALSE; real t = 1.f; long seen[MIND6_SEEN]; int seen_count = 0;
	long i, last = NONE; __m128 px, py, pz, vi, vj, vk, a, zero = _mm_setzero_ps();

	if (!mind6_phase || (flags & (_collision_test_objects_all_types_flags | FLAG(_collision_test_objects_bit) | FLAG(_collision_test_use_vehicle_physics_bit) | FLAG(_collision_test_try_to_keep_location_valid_bit)) & ~MIND6_FLAGS) != FLAG(_collision_test_objects_bit) || !(flags & MIND6_FLAGS) || !TEST_FLAG(flags, _collision_test_structure_bit))
	{
		struct collision_result collision;
	old:
		hit = collision_test_vector(flags, point, vector, ignore_object_index, &collision); if (distance != 0.f) *t_reference = collision.t; return hit;
	}
	if (!(flags & (FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit)))) flags |= FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit);
	SET_FLAG(bsp_flags, _collision_bsp_test_front_facing_surfaces_bit, TEST_FLAG(flags, _collision_test_front_facing_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_back_facing_surfaces_bit, TEST_FLAG(flags, _collision_test_back_facing_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_two_sided_surfaces_bit, TEST_FLAG(flags, _collision_test_ignore_two_sided_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_invisible_surfaces_bit, TEST_FLAG(flags, _collision_test_ignore_invisible_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_breakable_surfaces_bit, TEST_FLAG(flags, _collision_test_ignore_breakable_surfaces_bit));
	if (collision_bsp_test_vector(bsp_flags, global_collision_bsp_get(), MAXIMUM_BREAKABLE_SURFACES_PER_MAP, breakable_surface_flags_get(), point, vector, REAL_MAX, &result)) { t = result.t; hit = TRUE; }
	if (hit && (distance == 0.f || t * distance < 1.f)) goto done;
	if (TEST_FLAG(flags, _collision_test_media_bit) && result.leaf_count > 0 && result.leaf_indices[result.leaf_count - 1] != NONE)
	{
		long cluster_index = TAG_BLOCK_GET_ELEMENT(&structure->leaves, result.leaf_indices[result.leaf_count - 1] & LONG_MAX, struct structure_leaf)->cluster_index;
		short fog_designator = cluster_index != NONE ? TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, struct structure_cluster)->fog_designator : NONE;

		if (fog_designator != NONE && (fog_designator & 0x8000)) 		{	/* the surface of water, as in collision_test_vector */
			struct structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, fog_designator & SHORT_MAX, struct structure_fog_plane);

			if (fog_plane->runtime_material_type != NONE)
			{
				struct structure_fog_region *region = TAG_BLOCK_GET_ELEMENT(&structure->fog_regions, fog_plane->region_index, struct structure_fog_region);
				struct structure_fog_palette_entry *palette = TAG_BLOCK_GET_ELEMENT(&structure->fog_palette, region->fog_palette_index, struct structure_fog_palette_entry);
				struct fog_definition *fog = fog_definition_get(palette->fog.index); real_plane3d plane = fog_plane->plane; real above, projection;

				plane.d -= fog->distance_to_water_plane; above = plane3d_distance_to_point(&plane, point); projection = dot_product3d(vector, &plane.n);
				if ((above > 0.f) != (projection > 0.f) && fabs(above) < fabs(projection) && fabs(projection) >= _real_epsilon)
				{
					real t1 = -above / projection;

					if (t > t1) { t = t1; hit = TRUE; if (distance == 0.f || t * distance < 1.f) goto done; }
				}
			}
		}
	}
	if (result.leaf_count <= 0) goto done;
	if (MIND7(O_mind7_packs) && STEP6_PACKS && step6_packs_ready())
	{	/* the spheres are there already, of all objects, kept right all the time: no lists of our own to be read each step */
		struct object_header_datum const *headers = (struct object_header_datum const *)object_header_data->data; struct step6_line line;

		step6_line_new(&line, point, vector);
		structure_cluster_marker_begin();
		for (i = 0; i < result.leaf_count; i++)
		{
			long cluster_index = result.leaf_indices[i] == NONE ? NONE : TAG_BLOCK_GET_ELEMENT(&structure->leaves, result.leaf_indices[i] & LONG_MAX, struct structure_leaf)->cluster_index; int at;

			if (cluster_index == last || !structure_cluster_mark(cluster_index)) continue;
			last = cluster_index;
			for (at = step6_last[cluster_index]; at >= 0; )
			{
				struct step6_block const *b = &step6_blocks[at]; int mask;

				at = b->older; step6_fetch_block(at);
				for (mask = step6_block_line(b, &line) & b->live; mask; )
				{
					int const j = 31 - __builtin_clz(mask); long const index = b->index[j]; int k;

					mask ^= 1 << j;
					if (!TEST_FLAG(MIND6_SOLID, headers[DATUM_INDEX_TO_ABSOLUTE_INDEX(index)].type)) continue;
					for (k = 0; k < seen_count && seen[k] != index; k++) ;
					if (k < seen_count) continue;
					if (seen_count < MIND6_SEEN) seen[seen_count++] = index;
					if (mind6_object(index, flags, bsp_flags, point, vector, ignore_object_index, &t))
					{
						hit = TRUE;
						if (distance == 0.f || t * distance < 1.f) { structure_cluster_marker_end(); goto done; }
					}
				}
			}
		}
		structure_cluster_marker_end();
		goto done;
	}
	if (mind6_mark_phase != mind6_phase || mind6_mark_partition != mind6_partition)
	{
		mind6_mark_phase = mind6_phase; mind6_mark_partition = mind6_partition; mind6_used = 0;
		if (!++mind6_mark) { memset(mind6_lists, 0, sizeof mind6_lists); mind6_mark = 1; }
	}
	px = _mm_set1_ps(point->x); py = _mm_set1_ps(point->y); pz = _mm_set1_ps(point->z); vi = _mm_set1_ps(vector->i); vj = _mm_set1_ps(vector->j); vk = _mm_set1_ps(vector->k);
	a = _mm_add_ps(_mm_add_ps(_mm_mul_ps(vi, vi), _mm_mul_ps(vj, vj)), _mm_mul_ps(vk, vk));
	structure_cluster_marker_begin();
	for (i = 0; i < result.leaf_count; i++)
	{
		long cluster_index = result.leaf_indices[i] == NONE ? NONE : TAG_BLOCK_GET_ELEMENT(&structure->leaves, result.leaf_indices[i] & LONG_MAX, struct structure_leaf)->cluster_index; struct mind6_row const *row, *end;

		if (cluster_index == last || !structure_cluster_mark(cluster_index)) continue;
		last = cluster_index;
		if (mind6_lists[cluster_index].mark != mind6_mark && !mind6_read(cluster_index)) { structure_cluster_marker_end(); hit = FALSE; goto old; }
		for (row = &mind6_rows[mind6_lists[cluster_index].first], end = row + mind6_lists[cluster_index].count; row < end; row++)
		{	/* fast_vector_intersects_sphere for four, the same sums (as port_near_line in phys3_near.h) */
			__m128 x = _mm_sub_ps(px, _mm_load_ps(row->x)), y = _mm_sub_ps(py, _mm_load_ps(row->y)), z = _mm_sub_ps(pz, _mm_load_ps(row->z)), r = _mm_load_ps(row->r), c, b, in, m; int mask, j;

			c = _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)), _mm_mul_ps(r, r));
			b = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, vi), _mm_mul_ps(y, vj)), _mm_mul_ps(z, vk));
			/* the comparisons are instructions of their own: clang takes _mm_cmp, _mm_and and _mm_or chains apart into four times as many single ones (as in step6_packs.h) */
			in = MIND6_IS("lt", c, zero); m = MIND6_IS("nle", zero, b);		/* nle(0, b) is what _mm_cmpnge_ps(b, 0) is */
			if (!MIND6_BITS(MIND6_OR(in, m))) continue;
			x = _mm_sub_ps(_mm_mul_ps(b, b), _mm_mul_ps(a, c)); y = _mm_sub_ps(_mm_sub_ps(zero, a), b);
			m = MIND6_AND(m, MIND6_IS("nle", x, zero));
			mask = MIND6_BITS(MIND6_OR(in, MIND6_AND(m, MIND6_OR(MIND6_IS("lt", y, zero), MIND6_IS("lt", _mm_mul_ps(y, y), x)))));
			for (j = 0; mask; j++, mask >>= 1) if (mask & 1 && row->index[j] != NONE)
			{
				long index = row->index[j]; int k;

				for (k = 0; k < seen_count && seen[k] != index; k++) ;
				if (k < seen_count) continue;
				if (seen_count < MIND6_SEEN) seen[seen_count++] = index;		/* no room: tested twice, which changes nothing */
				if (mind6_object(index, flags, bsp_flags, point, vector, ignore_object_index, &t))
				{
					hit = TRUE;
					if (distance == 0.f || t * distance < 1.f) { structure_cluster_marker_end(); goto done; }
				}
			}
		}
	}
	structure_cluster_marker_end();
done:
	if (distance != 0.f) *t_reference = hit ? t : 1.f;
	return hit;
}
#endif
