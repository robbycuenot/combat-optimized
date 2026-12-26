/* the bounding spheres of the objects in each cluster, packed: a line or a sphere asks a cluster's list for the few objects near it, 100 times a step, and for each of some 20 to 100 objects the list, the
   header and the object itself had to be read, only to find that it is far. Here every cluster has its objects' spheres in blocks of four, ready to be tested four at a time.
   The order is that of the list in the game's memory: an object is added in front there and at the end here, the blocks are read from the last to the first. An object that leaves only loses its bit.
   Who writes: cluster_partitions.c is the only place that changes the lists; object_compute_node_matrices (objects.c) is the only place that writes a bounding sphere. A new level or a loaded game
   (port_state_loaded) makes everything new from the lists. While a picture is drawn between two steps (interp.h) the objects hold mixed spheres for a while: then the lists are walked as before, and what is
   added or moved in that time makes the blocks new afterwards. When the blocks run out the lists are walked as before. */
#include <xmmintrin.h>
struct step6_block { float x[4], y[4], z[4], r[4]; long index[4]; short next[4]; /* the same object in another cluster: block * 4 + place, -1 */ short older, newer, cluster; byte count, live; };
#ifndef STEP6_BLOCKS
#define STEP6_BLOCKS 320
#endif
extern struct step6_block step6_blocks[STEP6_BLOCKS]; extern short step6_last[]; extern int step6_packs_ready(void); extern void step6_pack_moved(long object_index, float const *sphere);
#ifndef STEP6_FORCE
#define STEP6_PACKS port_opt[O_step6_packs]
#else
#define STEP6_PACKS STEP6_FORCE
#endif

/* the tests of phys3_near.h for the four of a block, the same sums. The comparisons are instructions of their own: clang takes _mm_cmp, _mm_and and _mm_or chains apart into four times as many single ones */
#define STEP6_IS(op, a, b) ({ __m128 r_ = (a); __asm__("cmp" op "ps %1, %0" : "+x"(r_) : "x"((__m128)(b))); r_; })
#define STEP6_AND(a, b) ({ __m128 r_ = (a); __asm__("andps %1, %0" : "+x"(r_) : "x"((__m128)(b))); r_; })
#define STEP6_OR(a, b) ({ __m128 r_ = (a); __asm__("orps %1, %0" : "+x"(r_) : "x"((__m128)(b))); r_; })
#define STEP6_BITS(a) ({ int r_; __asm__("movmskps %1, %0" : "=r"(r_) : "x"((__m128)(a))); r_; })
struct step6_line { __m128 x, y, z, i, j, k, na; };		/* na: minus the vector's square */
static __forceinline void step6_line_new(struct step6_line *l, real_point3d const *point, real_vector3d const *vector)
{
	l->x = _mm_set1_ps(point->x); l->y = _mm_set1_ps(point->y); l->z = _mm_set1_ps(point->z); l->i = _mm_set1_ps(vector->i); l->j = _mm_set1_ps(vector->j); l->k = _mm_set1_ps(vector->k);
	l->na = _mm_sub_ps(_mm_setzero_ps(), _mm_add_ps(_mm_add_ps(_mm_mul_ps(l->i, l->i), _mm_mul_ps(l->j, l->j)), _mm_mul_ps(l->k, l->k)));
}
/* port_near_line */
static __forceinline int step6_block_line(struct step6_block const *o, struct step6_line const *l)
{
	__m128 x = _mm_sub_ps(l->x, _mm_load_ps(o->x)), y = _mm_sub_ps(l->y, _mm_load_ps(o->y)), z = _mm_sub_ps(l->z, _mm_load_ps(o->z)), r = _mm_load_ps(o->r), zero = _mm_setzero_ps(), b, c, hit, toward, disc, na;

	c = _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)), _mm_mul_ps(r, r));
	b = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, l->i), _mm_mul_ps(y, l->j)), _mm_mul_ps(z, l->k));
	hit = STEP6_IS("lt", c, zero); toward = STEP6_IS("nle", zero, b);
	disc = _mm_add_ps(_mm_mul_ps(b, b), _mm_mul_ps(l->na, c));		/* b * b - a * c */
	na = _mm_sub_ps(l->na, b);
	toward = STEP6_AND(toward, STEP6_IS("nle", disc, zero));
	return STEP6_BITS(STEP6_OR(hit, STEP6_AND(toward, STEP6_OR(STEP6_IS("lt", na, zero), STEP6_IS("lt", _mm_mul_ps(na, na), disc)))));
}
/* port_near_sphere */
static __forceinline int step6_block_sphere(struct step6_block const *o, struct step6_line const *l, __m128 radius)
{
	__m128 x = _mm_sub_ps(_mm_load_ps(o->x), l->x), y = _mm_sub_ps(_mm_load_ps(o->y), l->y), z = _mm_sub_ps(_mm_load_ps(o->z), l->z), r = _mm_add_ps(_mm_load_ps(o->r), radius);

	return STEP6_BITS(STEP6_IS("le", _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)), _mm_mul_ps(r, r)));
}
static __forceinline void step6_fetch_block(int at) { if (at >= 0) { char const *c = (char const *)&step6_blocks[at]; _mm_prefetch(c + 64, _MM_HINT_T0); _mm_prefetch(c, _MM_HINT_T0); _mm_prefetch(c + 32, _MM_HINT_T0); } }
#ifdef STEP6_CHECK
#define STEP6_PACK_CHECK(c) { long n_ = collideable_object_cluster_partition.cluster_first_data_references[c]; int a_ = step6_last[c], k_ = 3; for (; n_ != NONE; ) { struct data_reference const *r_ = (struct data_reference const *)collideable_object_cluster_partition.data_reference_data->data + (n_ & 0xffff); struct step6_block const *b_; \
	for (;;) { if (a_ < 0) __builtin_trap(); b_ = &step6_blocks[a_]; if (k_ < 0) { a_ = b_->older; k_ = 3; continue; } if (!(b_->live >> k_ & 1)) { k_--; continue; } break; } \
	{ float const *s_ = &object_get(r_->datum_index)->object.bounding_sphere_center.x; if (b_->index[k_] != r_->datum_index || memcmp(&b_->x[k_], s_, 4) || memcmp(&b_->y[k_], s_ + 1, 4) || memcmp(&b_->z[k_], s_ + 2, 4) || memcmp(&b_->r[k_], s_ + 3, 4)) __builtin_trap(); } k_--; n_ = r_->next_reference_index; } \
	for (; a_ >= 0; a_ = step6_blocks[a_].older, k_ = 3) for (; k_ >= 0; k_--) if (step6_blocks[a_].live >> k_ & 1) __builtin_trap(); }
#else
#define STEP6_PACK_CHECK(c)
#endif
#ifdef STEP6_PACKS_CODE
#ifndef STEP6_FULL
#define STEP6_FULL
#endif
struct step6_block step6_blocks[STEP6_BLOCKS] __attribute__((aligned(32))); short step6_last[MAXIMUM_CLUSTERS_PER_STRUCTURE]; static short step6_first[MAXIMUM_OBJECTS_PER_MAP], step6_free; static int step6_state; static long step6_loaded, step6_when;
extern int port_pose_applied; extern long port_state_loaded;		/* step6_state: 0 to be made, 1 good, 2 no room */
static void step6_pack_void(struct cluster_partition const *partition) { if (partition == &collideable_object_cluster_partition) step6_state = 0; }
static void step6_pack_put(long object_index, short cluster_index)
{
	struct step6_block *b; int n = step6_last[cluster_index], k; float const *s;

	if (port_pose_applied) { step6_state = 0; return; }

	if (n < 0 || step6_blocks[n].count == 4)
	{
		int old = n;

		if ((n = step6_free) < 0) { STEP6_FULL step6_state = (unsigned long)(game_time_get() - step6_when) < 30 ? 2 : 0; return; }		/* full of holes: pack them anew, at most once a second */
		b = &step6_blocks[n]; step6_free = b->older; b->older = old; b->newer = -1; b->cluster = cluster_index; b->count = b->live = 0;
		if (old >= 0) step6_blocks[old].newer = n;
		step6_last[cluster_index] = n;
	}
	b = &step6_blocks[n]; k = b->count++; b->live |= 1 << k; b->index[k] = object_index; b->next[k] = step6_first[object_index & 0xffff]; step6_first[object_index & 0xffff] = n * 4 + k;
	s = &((struct object_header_datum const *)object_header_data->data)[object_index & 0xffff].datum->object.bounding_sphere_center.x;
	b->x[k] = s[0]; b->y[k] = s[1]; b->z[k] = s[2]; b->r[k] = s[3];
}
static void step6_pack_take(long object_index, short cluster_index)
{
	short *at = &step6_first[object_index & 0xffff];

	while (*at >= 0)
	{
		struct step6_block *b = &step6_blocks[*at >> 2]; int n = *at >> 2, k = *at & 3;

		if (b->cluster == cluster_index && b->index[k] == object_index)
		{
			*at = b->next[k]; b->live &= ~(1 << k);
			if (!b->live)
			{
				if (b->older >= 0) step6_blocks[b->older].newer = b->newer;
				if (b->newer >= 0) step6_blocks[b->newer].older = b->older; else step6_last[cluster_index] = b->older;
				b->older = step6_free; step6_free = n;
			}
			return;
		}
		at = &b->next[k];
	}
	step6_state = 0;		/* not known: make it new */
}
static __attribute__((noinline)) int step6_packs_make(void)
{
	struct cluster_partition const *p = &collideable_object_cluster_partition; struct data_reference const *r = (struct data_reference const *)p->data_reference_data->data; int c, i, n; short order[2048];

	memset(step6_last, -1, sizeof step6_last); memset(step6_first, -1, sizeof step6_first); step6_state = 1; step6_loaded = port_state_loaded; step6_when = game_time_get();
	for (i = 0; i < STEP6_BLOCKS; i++) step6_blocks[i].older = i + 1; step6_blocks[STEP6_BLOCKS - 1].older = -1; step6_free = 0;
	for (c = 0; c < global_structure_bsp_get()->clusters.count; c++)
	{
		long next = p->cluster_first_data_references[c];

		for (n = 0; next != NONE && n < NUMBEROF(order); next = r[next & 0xffff].next_reference_index) order[n++] = next & 0xffff;
		while (n > 0 && step6_state == 1) step6_pack_put(r[order[--n]].datum_index, c);
	}
	return step6_state == 1;
}
int step6_packs_ready(void)
{
	if (port_pose_applied) return 0;
	if (step6_state == 1 && step6_loaded == port_state_loaded) return 1;
	if (step6_state == 2 && step6_loaded == port_state_loaded && (unsigned long)(game_time_get() - step6_when) < 30) return 0;
	return step6_packs_make();
}
void step6_pack_moved(long object_index, float const *s)
{
	int at;

	if (step6_state != 1) return;
	if (port_pose_applied) { step6_state = 0; return; }
	for (at = step6_first[object_index & 0xffff]; at >= 0; )
	{
		struct step6_block *b = &step6_blocks[at >> 2]; int k = at & 3;

		b->x[k] = s[0]; b->y[k] = s[1]; b->z[k] = s[2]; b->r[k] = s[3]; at = b->next[k];
	}
}
#endif
