/* rays along the ground, for characters that look for a way around things (structure_test_ray2d, source/ai/path_structure_bsp.c). One search casts up to some 2800 of them in a single step, from surface to
   surface, and nearly always over the same few dozen surfaces: 4800 times the edges and corners of a surface were fetched and four divisions done one after the other, 2 ms of that step.
   - What a ray needs of a surface is kept side by side: where its edges begin, where they lead, what lies behind them. Four edges are then worked out at once, by the same sums and one rounding each.
     What the sums cannot decide alike (an edge parallel to the ray, a sum that is no number, more than eight edges) goes the old way (collision_surface_test_line2d).
   - The search asks two of its six rays twice, bit for bit. The last four answers are kept. Not those that depended on whether a surface is broken.
   Level data does not change while it is loaded; port_tree_forget and the level's addresses and sizes tell when there is another. (Included in collision_bsp.c after fast_walk.h) */
#include "structure_bsp_definitions.h"
#include "path.h"
#define FLAT_RAYS port_opt[O_flat_rays]
enum { FLAT_SURFACES = 64, FLAT_ANSWERS = 4 };
/* four edges of a surface. from: + sign bit if the edge is this surface's second side; missing ones repeat the first. tag: surface * 2 + 1, the second four: surface * 2 + 2. more: there are second four */
struct flat_surface { float x[4], y[4], i[4], j[4]; unsigned long edge[4]; long next[4]; unsigned long tag, more; long spare[2]; };
struct flat_answer { unsigned long word[5]; long surface, broken_too; struct structure_test_ray2d_result out; };
static struct flat_surface flat_surfaces[FLAT_SURFACES] __attribute__((aligned(32))); static struct flat_answer flat_answers[FLAT_ANSWERS]; static unsigned long flat_level, flat_times; static unsigned long flat_keys[FLAT_ANSWERS]; static int flat_next;

static __attribute__((noinline)) int flat_surface_new(struct collision_bsp const *bsp, long surface_index, struct flat_surface *f)
{
	struct collision_surface const *surface = COL_SURF(&bsp->surfaces, surface_index); long const first = COL_SURF_EDGE(surface); long e = first; int n = 0, k, l, half; struct flat_surface *g = f; unsigned long edges[8]; float from[8][4]; long next[8];

	do
	{
		struct collision_edge const *edge = COL_EDGE(&bsp->edges, e); int side = COL_EDGE_SURFACE(edge, 1) == surface_index;
		real_point3d const *a = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, COL_EDGE_VERTEX(edge, 0), struct collision_vertex)->point, *b = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, COL_EDGE_VERTEX(edge, 1), struct collision_vertex)->point;

		if (n == 8) return 0;
		from[n][0] = a->x; from[n][1] = a->y; from[n][2] = b->x - a->x; from[n][3] = b->y - a->y; edges[n] = e | (side ? 0x80000000ul : 0); next[n] = COL_EDGE_SURFACE_OR_NONE(edge, !side); n++;
		e = COL_EDGE_EDGE(edge, side);
	}
	while (e != first);
	if (n > 4) f = &flat_surfaces[(f - flat_surfaces) & ~1], g = f + 1;
	for (half = 0; half < (n > 4 ? 2 : 1); half++)
	{
		struct flat_surface *h = half ? g : f;

		for (k = 0; k < 4; k++) { l = half * 4 + k; if (l >= n) l = half * 4; h->x[k] = from[l][0]; h->y[k] = from[l][1]; h->i[k] = from[l][2]; h->j[k] = from[l][3]; h->edge[k] = edges[l]; h->next[k] = next[l]; }
		h->tag = surface_index * 2 + 1 + half; h->more = n > 4;
	}
	return 1;
}
/* as instructions of their own: with SSE1 only the compiler takes masks apart, one number at a time */
#define FLAT_OP(name, op) static __forceinline __m128 flat_##name(__m128 a, __m128 b) { __asm__(op " %1, %0" : "+x"(a) : "x"(b)); return a; }
FLAT_OP(less, "cmpltps") FLAT_OP(same, "cmpeqps") FLAT_OP(unordered, "cmpunordps") FLAT_OP(and, "andps") FLAT_OP(not_and, "andnps") FLAT_OP(or, "orps") FLAT_OP(xor, "xorps")
static __forceinline int flat_bits(__m128 a) { int b; __asm__("movmskps %1, %0" : "=r"(b) : "x"(a)); return b; }
static unsigned long const flat_sign[4] __attribute__((aligned(16))) = { 0x80000000ul, 0x80000000ul, 0x80000000ul, 0x80000000ul };
struct flat_ray { __m128 px, py, vx, vy, distance; };
/* a bit for each edge the ray comes in over after its end (the low four) or goes out over before its end (the next four), and the times. NONE: not to be decided here */
static __forceinline int flat_edges(struct flat_surface const *f, struct flat_ray const *r, float *times)
{
	__m128 const zero = _mm_setzero_ps(), ex = _mm_load_ps(f->i), ey = _mm_load_ps(f->j), qx = _mm_sub_ps(r->px, _mm_load_ps(f->x)), qy = _mm_sub_ps(r->py, _mm_load_ps(f->y));
	__m128 const direction = _mm_sub_ps(_mm_mul_ps(r->vx, ey), _mm_mul_ps(r->vy, ex)), t = _mm_div_ps(_mm_sub_ps(_mm_mul_ps(ex, qy), _mm_mul_ps(ey, qx)), direction);
	__m128 const in = flat_less(flat_xor(flat_and(_mm_load_ps((float const *)flat_sign), _mm_load_ps((float const *)f->edge)), direction), zero);
	int const out_bits = flat_bits(flat_not_and(in, flat_less(t, r->distance))), in_bits = flat_bits(flat_and(flat_less(r->distance, t), in));

	_mm_store_ps(times, t);
	if (flat_bits(flat_or(flat_same(direction, zero), flat_unordered(t, t)))) return NONE;
	return in_bits | out_bits << 4;
}
/* collision_surface_test_line2d as far as a ray of this length needs it: 0 if it ends on this surface, else 1. The first of equal times counts, as there */
static __forceinline int flat_surface_test(struct collision_bsp const *bsp, long surface_index, real_point2d const *point, real_vector2d const *vector, struct flat_ray const *ray, real distance, struct collision_surface_test_line2d_result *r)
{
	struct flat_surface *f = &flat_surfaces[surface_index & FLAT_SURFACES - 1]; float t[8] __attribute__((aligned(16))); int bits, more = 0;

	if (__builtin_expect(f->tag != (unsigned long)surface_index * 2 + 1, 0))
	{
		struct flat_surface *g = &flat_surfaces[surface_index & FLAT_SURFACES - 2];

		if (g->tag != (unsigned long)surface_index * 2 + 1) { if (!flat_surface_new(bsp, surface_index, f)) goto old; if (f->tag != (unsigned long)surface_index * 2 + 1) f = g; }
		else f = g;
	}
	if ((bits = flat_edges(f, ray, t)) == NONE) goto old;
	if (f->more)
	{
		if (f[1].tag != (unsigned long)surface_index * 2 + 2) flat_surface_new(bsp, surface_index, f);
		if ((more = flat_edges(f + 1, ray, t + 4)) == NONE) goto old;
	}
	if (!(bits | more)) return 0;
	r->enter_t = -FLT_MAX; r->exit_t = FLT_MAX; r->enter_edge_index = r->enter_surface_index = r->exit_edge_index = r->exit_surface_index = NONE;
	bits = bits & 0xf | (more & 0xf) << 4 | (bits & 0xf0) << 4 | (more & 0xf0) << 8;
	do
	{
		int const k = __builtin_ctz(bits), e = k & 7; struct flat_surface const *g = &f[e >> 2]; float const time = t[e];

		bits &= bits - 1;
		if (k < 8) { if (time > r->enter_t) { r->enter_t = time; r->enter_edge_index = g->edge[e & 3] & LONG_MAX; r->enter_surface_index = g->next[e & 3]; } }
		else if (time < r->exit_t) { r->exit_t = time; r->exit_edge_index = g->edge[e & 3] & LONG_MAX; r->exit_surface_index = g->next[e & 3]; }
	}
	while (bits);
	return 1;
old:
	collision_surface_test_line2d(bsp, surface_index, _z, TRUE, point, vector, r);
	return 1;
}
static __forceinline int flat_walkable(struct collision_bsp const *bsp, byte const *ground, byte const *whole, boolean ignore_broken_surfaces, long surface_index, int *asked)
{
	byte const kind = ground[surface_index]; struct collision_surface const *surface;

	if (!kind) return 0;
	if (ignore_broken_surfaces || !TEST_FLAG(kind, PATHFINDING_SURFACE_BREAKABLE_BIT)) return 1;
	*asked = 1; surface = COL_SURF(&bsp->surfaces, surface_index);
	return BIT_VECTOR_TEST_FLAG((long const *)whole, COL_SURF_BREAK(surface)) != 0;
}
/* structure_test_ray2d */
boolean port_flat_ray(struct structure_bsp const *structure, boolean ignore_broken_surfaces, real_point2d const *point, long surface_index, real_vector2d const *direction, real distance, struct structure_test_ray2d_result *result)
{
	struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp); byte const *ground = structure->pathfinding_surfaces.address, *whole = breakable_surface_flags_get();
	unsigned long const level = (unsigned long)bsp->surfaces.address ^ (unsigned long)bsp->edges.address * 3 ^ bsp->surfaces.count << 12; union { float in[5]; unsigned long word[5]; } const q = { { point->x, point->y, direction->i, direction->j, distance } }; unsigned long const key = q.word[0] + q.word[1] * 3 + q.word[2] * 5 + q.word[3] * 9 + q.word[4]; long const start = surface_index; int i, asked = 0; boolean hit = FALSE; struct collision_surface_test_line2d_result r; struct flat_ray ray;

	if (level != flat_level || flat_times != port_tree_times) { memset(flat_surfaces, 0, sizeof flat_surfaces); memset(flat_answers, -1, sizeof flat_answers); memset(flat_keys, 0, sizeof flat_keys); flat_level = level; flat_times = port_tree_times; }
	for (i = 0; i < FLAT_ANSWERS; i++)
	{
		struct flat_answer const *a = &flat_answers[i];

		if (flat_keys[i] == key && a->surface == start && !((a->word[0] ^ q.word[0]) | (a->word[1] ^ q.word[1]) | (a->word[2] ^ q.word[2]) | (a->word[3] ^ q.word[3]) | (a->word[4] ^ q.word[4])) && a->broken_too == ignore_broken_surfaces) { *result = a->out; return result->edge_index != NONE; }
	}
	ray.px = _mm_set1_ps(q.in[0]); ray.py = _mm_set1_ps(q.in[1]); ray.vx = _mm_set1_ps(q.in[2]); ray.vy = _mm_set1_ps(q.in[3]); ray.distance = _mm_set1_ps(distance);
	result->distance = distance; result->edge_index = NONE;
	while (flat_surface_test(bsp, surface_index, point, direction, &ray, distance, &r))
	{
		if (distance < r.enter_t && flat_walkable(bsp, ground, whole, ignore_broken_surfaces, r.enter_surface_index, &asked)) { surface_index = r.enter_surface_index; continue; }
		if (distance > r.exit_t && flat_walkable(bsp, ground, whole, ignore_broken_surfaces, r.exit_surface_index, &asked)) { surface_index = r.exit_surface_index; continue; }
		if (distance < r.enter_t) { result->distance = r.enter_t; result->edge_index = r.enter_edge_index; hit = TRUE; }
		else if (distance > r.exit_t) { result->distance = r.exit_t; result->edge_index = r.exit_edge_index; hit = TRUE; }
		break;
	}
	result->surface_index = surface_index;
	if (!asked) { struct flat_answer *a = &flat_answers[flat_next]; flat_keys[flat_next] = key; flat_next = flat_next + 1 & FLAT_ANSWERS - 1; for (i = 0; i < 5; i++) a->word[i] = q.word[i]; a->surface = start; a->broken_too = ignore_broken_surfaces; a->out = *result; }
	return hit;
}
