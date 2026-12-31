/* the bounding spheres of the objects in each cluster, packed: a line or a sphere asks a cluster's list for the few objects near it, 100 times a step, and for each of some 20 to 100 objects the list, the
   header and the object itself had to be read, only to find that it is far. Here every cluster has its objects' spheres in blocks of four, ready to be tested four at a time.
   The order is that of the list in the game's memory: an object is added in front there and at the end here, the blocks are read from the last to the first. An object that leaves only loses its bit.
   Who writes: cluster_partitions.c is the only place that changes the lists; object_compute_node_matrices (objects.c) is the only place that writes a bounding sphere. A new level or a loaded game
   (port_state_loaded) makes everything new from the lists. While a picture is drawn between two steps (interpolation.h) the objects hold mixed spheres for a while: then the lists are walked as before, and what is
   added or moved in that time makes the blocks new afterwards. When the blocks run out the lists are walked as before. */
#include <xmmintrin.h>
struct nearby_block { float x[4], y[4], z[4], r[4]; long index[4]; short next[4]; /* the same object in another cluster: block * 4 + place, -1 */ short older, newer, cluster; byte count, live; };
#ifndef NEARBY_BLOCKS
#define NEARBY_BLOCKS 320
#endif
extern struct nearby_block nearby_blocks[NEARBY_BLOCKS]; extern short nearby_last[]; extern int nearby_packs_ready(void); extern void nearby_pack_moved(long object_index, float const *sphere);
#ifndef NEARBY_FORCE
#define NEARBY_PACKS port_opt[O_packed_spheres]
#else
#define NEARBY_PACKS NEARBY_FORCE
#endif

/* the tests of near_objects.h for the four of a block, the same sums. The comparisons are instructions of their own: clang takes _mm_cmp, _mm_and and _mm_or chains apart into four times as many single ones */
#define NEARBY_IS(op, a, b) ({ __m128 r_ = (a); __asm__("cmp" op "ps %1, %0" : "+x"(r_) : "x"((__m128)(b))); r_; })
#define NEARBY_AND(a, b) ({ __m128 r_ = (a); __asm__("andps %1, %0" : "+x"(r_) : "x"((__m128)(b))); r_; })
#define NEARBY_OR(a, b) ({ __m128 r_ = (a); __asm__("orps %1, %0" : "+x"(r_) : "x"((__m128)(b))); r_; })
#define NEARBY_BITS(a) ({ int r_; __asm__("movmskps %1, %0" : "=r"(r_) : "x"((__m128)(a))); r_; })
struct nearby_line { __m128 x, y, z, i, j, k, na; };		/* na: minus the vector's square */
static __forceinline void nearby_line_new(struct nearby_line *l, real_point3d const *point, real_vector3d const *vector)
{
	l->x = _mm_set1_ps(point->x); l->y = _mm_set1_ps(point->y); l->z = _mm_set1_ps(point->z); l->i = _mm_set1_ps(vector->i); l->j = _mm_set1_ps(vector->j); l->k = _mm_set1_ps(vector->k);
	l->na = _mm_sub_ps(_mm_setzero_ps(), _mm_add_ps(_mm_add_ps(_mm_mul_ps(l->i, l->i), _mm_mul_ps(l->j, l->j)), _mm_mul_ps(l->k, l->k)));
}
/* port_near_line */
static __forceinline int nearby_block_line(struct nearby_block const *o, struct nearby_line const *l)
{
	__m128 x = _mm_sub_ps(l->x, _mm_load_ps(o->x)), y = _mm_sub_ps(l->y, _mm_load_ps(o->y)), z = _mm_sub_ps(l->z, _mm_load_ps(o->z)), r = _mm_load_ps(o->r), zero = _mm_setzero_ps(), b, c, hit, toward, disc, na;

	c = _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)), _mm_mul_ps(r, r));
	b = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, l->i), _mm_mul_ps(y, l->j)), _mm_mul_ps(z, l->k));
	hit = NEARBY_IS("lt", c, zero); toward = NEARBY_IS("nle", zero, b);
	disc = _mm_add_ps(_mm_mul_ps(b, b), _mm_mul_ps(l->na, c));		/* b * b - a * c */
	na = _mm_sub_ps(l->na, b);
	toward = NEARBY_AND(toward, NEARBY_IS("nle", disc, zero));
	return NEARBY_BITS(NEARBY_OR(hit, NEARBY_AND(toward, NEARBY_OR(NEARBY_IS("lt", na, zero), NEARBY_IS("lt", _mm_mul_ps(na, na), disc)))));
}
/* the same with spheres `more` larger */
static __forceinline int nearby_block_line_wide(struct nearby_block const *o, struct nearby_line const *l, float more)
{
	__m128 x = _mm_sub_ps(l->x, _mm_load_ps(o->x)), y = _mm_sub_ps(l->y, _mm_load_ps(o->y)), z = _mm_sub_ps(l->z, _mm_load_ps(o->z)), r = _mm_add_ps(_mm_load_ps(o->r), _mm_set1_ps(more)), zero = _mm_setzero_ps(), b, c, hit, toward, disc, na;

	c = _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)), _mm_mul_ps(r, r));
	b = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, l->i), _mm_mul_ps(y, l->j)), _mm_mul_ps(z, l->k));
	hit = NEARBY_IS("lt", c, zero); toward = NEARBY_IS("nle", zero, b);
	disc = _mm_add_ps(_mm_mul_ps(b, b), _mm_mul_ps(l->na, c));
	na = _mm_sub_ps(l->na, b);
	toward = NEARBY_AND(toward, NEARBY_IS("nle", disc, zero));
	return NEARBY_BITS(NEARBY_OR(hit, NEARBY_AND(toward, NEARBY_OR(NEARBY_IS("lt", na, zero), NEARBY_IS("lt", _mm_mul_ps(na, na), disc)))));
}
/* port_near_sphere */
static __forceinline int nearby_block_sphere(struct nearby_block const *o, struct nearby_line const *l, __m128 radius)
{
	__m128 x = _mm_sub_ps(_mm_load_ps(o->x), l->x), y = _mm_sub_ps(_mm_load_ps(o->y), l->y), z = _mm_sub_ps(_mm_load_ps(o->z), l->z), r = _mm_add_ps(_mm_load_ps(o->r), radius);

	return NEARBY_BITS(NEARBY_IS("le", _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)), _mm_mul_ps(r, r)));
}
static __forceinline void nearby_fetch_block(int at) { if (at >= 0) { char const *c = (char const *)&nearby_blocks[at]; _mm_prefetch(c + 64, _MM_HINT_T0); _mm_prefetch(c, _MM_HINT_T0); _mm_prefetch(c + 32, _MM_HINT_T0); } }
#ifdef NEARBY_CHECK
#define NEARBY_PACK_CHECK(c) { long n_ = collideable_object_cluster_partition.cluster_first_data_references[c]; int a_ = nearby_last[c], k_ = 3; for (; n_ != NONE; ) { struct data_reference const *r_ = (struct data_reference const *)collideable_object_cluster_partition.data_reference_data->data + (n_ & 0xffff); struct nearby_block const *b_; \
	for (;;) { if (a_ < 0) __builtin_trap(); b_ = &nearby_blocks[a_]; if (k_ < 0) { a_ = b_->older; k_ = 3; continue; } if (!(b_->live >> k_ & 1)) { k_--; continue; } break; } \
	{ float const *s_ = &object_get(r_->datum_index)->object.bounding_sphere_center.x; if (b_->index[k_] != r_->datum_index || memcmp(&b_->x[k_], s_, 4) || memcmp(&b_->y[k_], s_ + 1, 4) || memcmp(&b_->z[k_], s_ + 2, 4) || memcmp(&b_->r[k_], s_ + 3, 4)) __builtin_trap(); } k_--; n_ = r_->next_reference_index; } \
	for (; a_ >= 0; a_ = nearby_blocks[a_].older, k_ = 3) for (; k_ >= 0; k_--) if (nearby_blocks[a_].live >> k_ & 1) __builtin_trap(); }
#else
#define NEARBY_PACK_CHECK(c)
#endif
#include "port/collision/near_briefs.h"
#ifdef NEARBY_PACKS_CODE
#ifndef NEARBY_FULL
#define NEARBY_FULL
#endif
struct nearby_block nearby_blocks[NEARBY_BLOCKS] __attribute__((aligned(32))); short nearby_last[MAXIMUM_CLUSTERS_PER_STRUCTURE]; static short nearby_first[MAXIMUM_OBJECTS_PER_MAP], nearby_free; static int nearby_state; static long nearby_loaded, nearby_when;
extern int port_pose_applied; extern long port_state_loaded;		/* nearby_state: 0 to be made, 1 good, 2 no room */
static void nearby_pack_void(struct cluster_partition const *partition) { if (partition == &collideable_object_cluster_partition) nearby_state = 0; }
static void nearby_pack_put(long object_index, short cluster_index)
{
	struct nearby_block *b; int n = nearby_last[cluster_index], k; float const *s;

	if (port_pose_applied) { nearby_state = 0; return; }

	if (n < 0 || nearby_blocks[n].count == 4)
	{
		int old = n;

		if ((n = nearby_free) < 0) { NEARBY_FULL nearby_state = (unsigned long)(game_time_get() - nearby_when) < 30 ? 2 : 0; return; }		/* full of holes: pack them anew, at most once a second */
		b = &nearby_blocks[n]; nearby_free = b->older; b->older = old; b->newer = -1; b->cluster = cluster_index; b->count = b->live = 0; nearby_briefs[n].older = old; nearby_briefs[n].solid = 0;
		if (old >= 0) nearby_blocks[old].newer = n;
		nearby_last[cluster_index] = n;
	}
	b = &nearby_blocks[n]; k = b->count++; b->live |= 1 << k; b->index[k] = object_index; b->next[k] = nearby_first[object_index & 0xffff]; nearby_first[object_index & 0xffff] = n * 4 + k;
	s = &((struct object_header_datum const *)object_header_data->data)[object_index & 0xffff].datum->object.bounding_sphere_center.x;
	b->x[k] = s[0]; b->y[k] = s[1]; b->z[k] = s[2]; b->r[k] = s[3]; if (nearby_briefs_kept) nearby_brief_put(n, k, s);
	if (TEST_FLAG(FLAG(_object_type_vehicle) | FLAG(_object_type_scenery) | FLAG(_object_type_machine), object_header_get(object_index)->type)) nearby_briefs[n].solid |= 1 << k;
}
static void nearby_pack_take(long object_index, short cluster_index)
{
	short *at = &nearby_first[object_index & 0xffff];

	while (*at >= 0)
	{
		struct nearby_block *b = &nearby_blocks[*at >> 2]; int n = *at >> 2, k = *at & 3;

		if (b->cluster == cluster_index && b->index[k] == object_index)
		{
			*at = b->next[k]; b->live &= ~(1 << k);
			if (!b->live)
			{
				if (b->older >= 0) nearby_blocks[b->older].newer = b->newer;
				if (b->newer >= 0) nearby_briefs[b->newer].older = nearby_blocks[b->newer].older = b->older; else nearby_last[cluster_index] = b->older;
				b->older = nearby_free; nearby_free = n;
			}
			return;
		}
		at = &b->next[k];
	}
	nearby_state = 0;		/* not known: make it new */
}
static __attribute__((noinline)) int nearby_packs_make(void)
{
	struct cluster_partition const *p = &collideable_object_cluster_partition; struct data_reference const *r = (struct data_reference const *)p->data_reference_data->data; int c, i, n; short order[2048];

	memset(nearby_last, -1, sizeof nearby_last); memset(nearby_first, -1, sizeof nearby_first); nearby_state = 1; nearby_briefs_kept = NEAR_BRIEFS; nearby_loaded = port_state_loaded; nearby_when = game_time_get();
	for (i = 0; i < NEARBY_BLOCKS; i++) nearby_blocks[i].older = i + 1; nearby_blocks[NEARBY_BLOCKS - 1].older = -1; nearby_free = 0;
	for (c = 0; c < global_structure_bsp_get()->clusters.count; c++)
	{
		long next = p->cluster_first_data_references[c];

		for (n = 0; next != NONE && n < NUMBEROF(order); next = r[next & 0xffff].next_reference_index) order[n++] = next & 0xffff;
		while (n > 0 && nearby_state == 1) nearby_pack_put(r[order[--n]].datum_index, c);
	}
	return nearby_state == 1;
}
int nearby_packs_ready(void)
{
	if (port_pose_applied) return 0;
	if (nearby_state == 1 && nearby_loaded == port_state_loaded && nearby_briefs_kept == NEAR_BRIEFS) return 1;
	if (nearby_state == 2 && nearby_loaded == port_state_loaded && (unsigned long)(game_time_get() - nearby_when) < 30) return 0;
	return nearby_packs_make();
}
void nearby_pack_moved(long object_index, float const *s)
{
	int at;

	if (nearby_state != 1) return;
	if (port_pose_applied) { nearby_state = 0; return; }
	for (at = nearby_first[object_index & 0xffff]; at >= 0; )
	{
		struct nearby_block *b = &nearby_blocks[at >> 2]; int k = at & 3;

		b->x[k] = s[0]; b->y[k] = s[1]; b->z[k] = s[2]; b->r[k] = s[3]; if (nearby_briefs_kept) nearby_brief_put(at >> 2, k, s); at = b->next[k];
	}
}
#endif
