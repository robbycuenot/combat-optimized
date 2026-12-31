/* Which triangles does a moving light or a shadow really change, and where in the picture? Included by structure_render.c.
   Surfaces that cannot change a pixel leave the list before their triangles are copied; what is left of the others (inside the light's ball or the shadow's box, and in view)
   goes to port_left[] for the rectangle or the slices that port_box_clip (light_rectangle.h) sets. */
#include "port/system/port.h"
#include "port/world/light_job.h"
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
extern int lamp_shadow_large(struct lamp_job const *job, real_matrix4x3 const *matrix, float radius);
int lamp_shade;		/* option lamp_shade as it was when the shadow being made began */
int lamp_large = TRUE;		/* the shadow being made covers much of the picture */
extern int lamp_light_job(long light_index, int specular, long count, struct lamp_job *job), lamp_shadow_job(struct lamp_job *job), lamp_shadow_view(struct lamp_job *job), lamp_ready, lamp_reach_known;
extern float lamp_reach[8], lamp_rect[4], port_left[][2]; extern unsigned char port_left_last[]; extern int port_left_count;
enum { LAMP_LEFT = 768 /* PORT_LEFT */, LAMP_KEPT = 1024 };
static long lamp_kept[LAMP_KEPT], lamp_kept_count = -1; static real_matrix4x3 const *lamp_matrix; static real lamp_radius;		/* of the shadow being made */
struct lamp_corner { real_point3d position; unsigned long normal, binormal, tangent; real_point2d texcoord; };		/* environment_vertex_compressed */
/* what is left of a triangle, one row for each number of a corner: X, Y, W in the picture, then up to five of its own. a, b: two of them that are cut and copied in turn */
typedef struct { float n[8][20]; } lamp_shape __attribute__((aligned(16)));

static __attribute__((noinline)) int lamp_cut_through(lamp_shape **shape, lamp_shape **other, int count, int rows, int out, float const *d)
{
	lamp_shape *a = *shape, *b = *other; int k, first, last, n, e, g, m;

	/* the corners inside follow each other: first .. last (around the end) */
	first = 0; if (out & 1) first = __builtin_ctz(~out); else { k = 31 - __builtin_clz(out); first = k + 1 == count ? 0 : k + 1; }
	n = count - __builtin_popcount(out);
	last = first + n - 1; if (last >= count) last -= count;
	for (k = 0, m = first; k < n; k++) { for (e = 0; e < rows; e++) b->n[e][k] = a->n[e][m]; if (++m == count) m = 0; }
	g = last + 1 == count ? 0 : last + 1; { float f = d[last] / (d[last] - d[g]); for (e = 0; e < rows; e++) b->n[e][n] = a->n[e][last] + (a->n[e][g] - a->n[e][last]) * f; }
	g = first ? first - 1 : count - 1; { float f = d[first] / (d[first] - d[g]); for (e = 0; e < rows; e++) b->n[e][n + 1] = a->n[e][first] + (a->n[e][g] - a->n[e][first]) * f; }
	*shape = b; *other = a;
	return n + 2;
}
/* keeps the side where p * row i + q * row j + s * row g + r >= 0. Returns the number of corners */
static __attribute__((noinline)) int lamp_cut(lamp_shape **shape, lamp_shape **other, int count, int rows, int i, float p, int j, float q, int g, float s, float r)
{
	lamp_shape const *a = *shape; float d[20] __attribute__((aligned(16))); __m128 P = _mm_set1_ps(p), Q = _mm_set1_ps(q), T = _mm_set1_ps(s), O = _mm_set1_ps(r); int k, out = 0, all = (1 << count) - 1;

	for (k = 0; k < count; k += 4)
	{
		__m128 v = _mm_add_ps(_mm_add_ps(_mm_mul_ps(P, _mm_load_ps(&a->n[i][k])), _mm_mul_ps(Q, _mm_load_ps(&a->n[j][k]))), _mm_add_ps(_mm_mul_ps(T, _mm_load_ps(&a->n[g][k])), O));
		_mm_store_ps(&d[k], v); out |= _mm_movemask_ps(v) << k;
	}
	out &= all;
	if (!out) return count;
	if (out == all) return 0;
	return lamp_cut_through(shape, other, count, rows, out, d);
}
static __attribute__((noinline)) int lamp_cut_both(lamp_shape **shape, lamp_shape **other, int count, int rows, int i, float p, int j, float q, float low, float high)
{
	if (!(count = lamp_cut(shape, other, count, rows, i, p, j, q, i, 0.f, -low))) return 0;
	return lamp_cut(shape, other, count, rows, i, -p, j, -q, i, 0.f, high);
}
static __attribute__((noinline)) int lamp_cut_sides(lamp_shape **shape, lamp_shape **other, int count, int rows, int i, float p, int j, float q, int g, float r)
{
	if (!(count = lamp_cut(shape, other, count, rows, i, p, j, q, g, r, 0.f))) return 0;
	return lamp_cut(shape, other, count, rows, i, -p, j, -q, g, r, 0.f);
}
/* keeps the part where low <= p * row i + q * row j <= high. Mostly nothing has to be cut, so both are looked at in one go */
static __forceinline int lamp_between(lamp_shape **shape, lamp_shape **other, int count, int rows, int i, float p, int j, float q, float low, float high)
{
	lamp_shape const *a = *shape; __m128 L = _mm_set1_ps(low), H = _mm_set1_ps(high); int k = 0, out = 0;		/* no comparisons: this compiler takes them apart */

	do
	{
		__m128 v = _mm_load_ps(&a->n[i][k]); if (p != 1.f) v = _mm_mul_ps(v, _mm_set1_ps(p)); if (q != 0.f) v = _mm_add_ps(v, _mm_mul_ps(_mm_load_ps(&a->n[j][k]), _mm_set1_ps(q)));
		out |= _mm_movemask_ps(_mm_min_ps(_mm_sub_ps(v, L), _mm_sub_ps(H, v))) << k; k += 4;
	}
	while (k < count);
	if (!(out & ((1 << count) - 1))) return count;
	return lamp_cut_both(shape, other, count, rows, i, p, j, q, low, high);
}
/* keeps the part where |p * row i + q * row j| <= r * row g */
static __forceinline int lamp_within(lamp_shape **shape, lamp_shape **other, int count, int rows, int i, float p, int j, float q, int g, float r)
{
	lamp_shape const *a = *shape; int k = 0, out = 0;

	do
	{
		__m128 v = _mm_load_ps(&a->n[i][k]), w = _mm_load_ps(&a->n[g][k]); if (p != 1.f) v = _mm_mul_ps(v, _mm_set1_ps(p)); if (q != 0.f) v = _mm_add_ps(v, _mm_mul_ps(_mm_load_ps(&a->n[j][k]), _mm_set1_ps(q))); if (r != 1.f) w = _mm_mul_ps(w, _mm_set1_ps(r));
		out |= _mm_movemask_ps(_mm_min_ps(_mm_sub_ps(w, v), _mm_add_ps(w, v))) << k; k += 4;
	}
	while (k < count);
	if (!(out & ((1 << count) - 1))) return count;
	return lamp_cut_sides(shape, other, count, rows, i, p, j, q, g, r);
}
/* cuts at the edges of the view and notes the rest. FALSE: nothing in view */
static __attribute__((noinline)) boolean lamp_keep(lamp_shape **shape, lamp_shape **other, int count)
{
	lamp_shape *a; int i;

	if (!(count = lamp_between(shape, other, count, 3, 2, 1.f, 2, 0.f, .004f, 1e30f))) return FALSE;
	if (!(count = lamp_within(shape, other, count, 3, 0, 1.f, 0, 0.f, 2, 1.f))) return FALSE;
	if (!(count = lamp_within(shape, other, count, 3, 1, 1.f, 1, 0.f, 2, 1.f))) return FALSE;
	a = *shape;
	if (port_left_count >= 0 && port_left_count + count > LAMP_LEFT) port_left_count = -1;		/* too many: only the rectangle */
	for (i = 0; i < count; i++)
	{
		float w = 1.f / a->n[2][i], x = a->n[0][i] * w, y = a->n[1][i] * w, *r = lamp_rect;
		if (x < r[0]) r[0] = x; if (y < r[1]) r[1] = y; if (x > r[2]) r[2] = x; if (y > r[3]) r[3] = y;
		if (port_left_count >= 0) { port_left[port_left_count][0] = x; port_left[port_left_count][1] = y; port_left_last[port_left_count++] = i == count - 1; }
	}
	return TRUE;
}
static __forceinline float lamp_dot(__m128 a, __m128 b)
{
	__m128 p = _mm_mul_ps(a, b); float f; p = _mm_add_ss(_mm_add_ss(p, _mm_shuffle_ps(p, p, 1)), _mm_movehl_ps(p, p)); _mm_store_ss(&f, p); return f;
}
static __forceinline __m128 lamp_cross(__m128 a, __m128 b)
{
	__m128 c = _mm_sub_ps(_mm_mul_ps(a, _mm_shuffle_ps(b, b, 0xc9)), _mm_mul_ps(_mm_shuffle_ps(a, a, 0xc9), b)); return _mm_shuffle_ps(c, c, 0xc9);
}
static __forceinline float lamp_root(float f)		/* 1 / root, good to 1 in 3000 */
{
	__m128 v = _mm_rsqrt_ss(_mm_set_ss(f)); _mm_store_ss(&f, v); return f;
}
static __forceinline __m128 lamp_unpack(unsigned long q)
{
	return _mm_setr_ps(((long)(q << 21) >> 21) * (1.f / 1023.f), ((long)(q << 10) >> 21) * (1.f / 1023.f), ((long)q >> 22) * (1.f / 511.f), 0.f);
}
/* What is kept of a surface of the level, for as long as the level stays: its plane and the ball around it, in a table of 2048 places (68 KB, made when first needed). A look at these four at a time
   settles most surfaces, without a look at their corners. Level data never changes while it is loaded; the mark is in the level itself, so another one, or the same loaded again, does not have it. */
enum { LAMP_PLACES = 2048, LAMP_FEW_PLACES = 512 };
static unsigned long lamp_place_mask = LAMP_PLACES - 1, lamp_table_turn;		/* option quick_lists asks the table for little: it takes the places from LAMP_FEW_PLACES on for its lists; turn: how often that has changed */
struct lamp_kept_surface { float n[3], d, c[3], r; };		/* n * place = d; no plane: n is 0. r is huge if nothing is known about it */
static struct { struct lamp_kept_surface *surface; unsigned short *tag; long mark; } lamp_table;
static long lamp_level(void);
struct lamp_walk { struct structure_surface const *surfaces; struct surface_run const *run; char const *vertices; long limit; boolean flat, usual; };
static __forceinline void lamp_walk_set(struct lamp_walk *walk) { walk->surfaces = (struct structure_surface const *)global_structure_bsp_get()->surfaces.address; walk->run = surface_runs; walk->limit = -1; walk->vertices = NULL; walk->flat = walk->usual = FALSE; }
static __attribute__((noinline)) void lamp_walk_on(struct lamp_walk *walk, long surface)
{
	struct surface_run const *last = surface_runs + surface_run_count; struct shader const *shader;

	if (walk->run < last && surface >= walk->run->end_surface_index)
	{	/* mostly one of the next, else by halves */
		struct surface_run const *low = walk->run + 1, *high = last; int k;
		for (k = 0; k < 3 && low < last && surface >= low->end_surface_index; k++) low++;
		if (k == 3) while (low < high) { struct surface_run const *middle = low + (high - low) / 2; if (surface >= middle->end_surface_index) low = middle + 1; else high = middle; }
		walk->run = low;
	}
	walk->flat = walk->usual = FALSE; if (walk->run >= last) return;
	walk->limit = walk->run->end_surface_index;
	walk->usual = surface >= walk->run->material->first_surface_index && walk->run->material->vertices.hardware_format && walk->run->material->vertices.type == _rasterizer_vertex_type_environment_compressed;
	if (!walk->usual) { walk->limit = -1; return; }
	walk->vertices = (char const *)(0x80000000 | ((unsigned long const *)walk->run->material->vertices.hardware_format)[1]); shader = walk->run->shader;
	if (shader->base.type == _shader_type_environment)
	{
		struct shader_environment const *e = shader_environment_get(shader);
		walk->flat = TEST_FLAG(e->environment.flags, _shader_environment_bump_map_is_specular_mask_bit) || e->environment.diffuse.bump_map.index == NONE;
	}
}
/* the corners of a surface; from call to call the numbers must grow. FALSE: not in the usual form */
static __forceinline boolean lamp_corners(struct lamp_walk *walk, long surface, struct lamp_corner const **c)
{
	struct structure_surface const *s = walk->surfaces + surface; int i;

	if (surface >= walk->limit) lamp_walk_on(walk, surface);
	if (!walk->usual) return FALSE;
	for (i = 0; i < 3; i++) c[i] = (struct lamp_corner const *)walk->vertices + s->vertex_indices[i];
	return TRUE;
}
static __attribute__((noinline)) void lamp_table_add(struct lamp_walk *walk, long surface)
{
	struct lamp_kept_surface *s = &lamp_table.surface[surface & lamp_place_mask]; struct lamp_corner const *c[3]; float a[3], b[3], n[3], f, most = 0.f; int i, k;

	if (!lamp_corners(walk, surface, c)) { memset(s, 0, sizeof(*s)); s->r = 1e30f; lamp_table.tag[surface & lamp_place_mask] = 0xffff; return; }		/* asked again next time */
	lamp_table.tag[surface & lamp_place_mask] = surface / LAMP_FEW_PLACES;
	for (i = 0; i < 3; i++)
	{
		float p = (&c[0]->position.x)[i], q = (&c[1]->position.x)[i], r = (&c[2]->position.x)[i];
		a[i] = q - p; b[i] = r - p; s->c[i] = (MIN(p, MIN(q, r)) + MAX(p, MAX(q, r))) * .5f;
	}
	n[0] = a[1]*b[2] - a[2]*b[1]; n[1] = a[2]*b[0] - a[0]*b[2]; n[2] = a[0]*b[1] - a[1]*b[0];
	f = n[0]*n[0] + n[1]*n[1] + n[2]*n[2]; f = f > 1e-10f ? 1.f / square_root(f) : 0.f;
	for (i = 0; i < 3; i++) s->n[i] = n[i] * f;
	s->d = s->n[0] * c[0]->position.x + s->n[1] * c[0]->position.y + s->n[2] * c[0]->position.z;
	for (k = 0; k < 3; k++) { float x = c[k]->position.x - s->c[0], y = c[k]->position.y - s->c[1], z = c[k]->position.z - s->c[2]; f = x*x + y*y + z*z; if (f > most) most = f; }
	s->r = square_root(most) * 1.0001f + .0005f;
}
static boolean lamp_table_ready(void)
{
	struct structure_bsp *bsp = global_structure_bsp_get(); static boolean failed; long mark = lamp_level();

	if (surface_run_count == NONE || failed || bsp->surfaces.count > LAMP_FEW_PLACES * 0xfffe) return FALSE;
	if (!lamp_table.surface)
	{
		char *p;
#if LAMP_OFFCHECK		/* the offline check has no such call */
		static char room[LAMP_PLACES * (sizeof(struct lamp_kept_surface) + 2)] __attribute__((aligned(32))); p = room;
#else
		p = MmAllocateContiguousMemoryEx(LAMP_PLACES * (sizeof(struct lamp_kept_surface) + 2), 0, 0x3ffb000, 0x1000, 4);
#endif
		if (!p) { failed = TRUE; return FALSE; }
		lamp_table.surface = (struct lamp_kept_surface *)p; lamp_table.tag = (unsigned short *)(p + LAMP_PLACES * sizeof(struct lamp_kept_surface));
	}
	if (lamp_table.mark != mark || (port_opt[O_quick_lists] != 0) != (lamp_place_mask != LAMP_PLACES - 1))
	{
		if ((port_opt[O_quick_lists] != 0) != (lamp_place_mask != LAMP_PLACES - 1)) { lamp_place_mask = (port_opt[O_quick_lists] ? LAMP_FEW_PLACES : LAMP_PLACES) - 1; lamp_table_turn++; }
		lamp_table.mark = mark;
		memset(lamp_table.tag, 0xff, LAMP_PLACES * 2);
	}
	return TRUE;
}
struct lamp_four { __m128 n[3], d, c[3], r; };
/* the next four; the last ones stand there more than once. Returns which count, 0: no more */
static __forceinline int lamp_fill(struct lamp_walk *walk, long const *list, long index, long count, struct lamp_four *four)
{
	float const *s[4]; int k, n = count - index; __m128 x, y, z, w; struct lamp_kept_surface const *table = lamp_table.surface; unsigned short const *tag = lamp_table.tag; unsigned long mask = lamp_place_mask;

	if (n <= 0) return 0;
	if (n > 4) n = 4;
	for (k = 0; k < n; k++)
	{
		unsigned long surface = list[index + k], place = surface & mask;
		if (tag[place] != surface / LAMP_FEW_PLACES) lamp_table_add(walk, surface);
		s[k] = (float const *)&table[place];
	}
	for (; k < 4; k++) s[k] = s[0];
	if (index + 11 < count) for (k = 0; k < 4; k++) _mm_prefetch((char const *)&table[list[index + 8 + k] & mask], _MM_HINT_T0);
	x = _mm_load_ps(s[0]); y = _mm_load_ps(s[1]); z = _mm_load_ps(s[2]); w = _mm_load_ps(s[3]); _MM_TRANSPOSE4_PS(x, y, z, w); four->n[0] = x; four->n[1] = y; four->n[2] = z; four->d = w;
	x = _mm_load_ps(s[0] + 4); y = _mm_load_ps(s[1] + 4); z = _mm_load_ps(s[2] + 4); w = _mm_load_ps(s[3] + 4); _MM_TRANSPOSE4_PS(x, y, z, w); four->c[0] = x; four->c[1] = y; four->c[2] = z; four->r = w;
	return (1 << n) - 1;
}
#define LAMP_ALONG(v, w) _mm_add_ps(_mm_add_ps(_mm_mul_ps((v)[0], (w)[0]), _mm_mul_ps((v)[1], (w)[1])), _mm_mul_ps((v)[2], (w)[2]))
/* the edges of the view as planes: left, right, bottom, top, near */
struct lamp_edges { __m128 n[5][3], d[5]; };
static void lamp_edges_set(struct lamp_job const *job, struct lamp_edges *edges)
{
	int k, j;
	for (k = 0; k < 5; k++)
	{
		float p[4], f; for (j = 0; j < 4; j++) p[j] = job->m[2][j] + (k == 4 ? 0.f : (k & 1 ? -1.f : 1.f) * job->m[k >> 1][j]);
		f = 1.f / square_root(p[0]*p[0] + p[1]*p[1] + p[2]*p[2]);
		for (j = 0; j < 3; j++) edges->n[k][j] = _mm_set1_ps(p[j] * f); edges->d[k] = _mm_set1_ps(p[3] * f);
	}
}
/* sign set: the ball is beyond an edge */
static __forceinline __m128 lamp_beyond(struct lamp_edges const *e, struct lamp_four const *four)
{
	__m128 x = four->c[0], y = four->c[1], z = four->c[2], least = _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(e->n[0][0], x), _mm_mul_ps(e->n[0][1], y)), _mm_mul_ps(e->n[0][2], z)), e->d[0]);
	#define LAMP_EDGE(k) least = _mm_min_ps(least, _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(e->n[k][0], x), _mm_mul_ps(e->n[k][1], y)), _mm_mul_ps(e->n[k][2], z)), e->d[k]));
	LAMP_EDGE(1) LAMP_EDGE(2) LAMP_EDGE(3) LAMP_EDGE(4)
	#undef LAMP_EDGE
	return _mm_add_ps(least, four->r);
}
/* the first three rows: the corners in the picture. FALSE: all beyond one edge of it */
static __forceinline boolean lamp_place(struct lamp_job const *job, struct lamp_corner const **c, lamp_shape *a, __m128 *p)
{
	__m128 x = _mm_loadu_ps(&c[0]->position.x), y = _mm_loadu_ps(&c[1]->position.x), z = _mm_loadu_ps(&c[2]->position.x), w = z, r[3]; int i;

	_MM_TRANSPOSE4_PS(x, y, z, w); p[0] = x; p[1] = y; p[2] = z;
	for (i = 0; i < 3; i++) { r[i] = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, _mm_set1_ps(job->m[i][0])), _mm_mul_ps(y, _mm_set1_ps(job->m[i][1]))), _mm_add_ps(_mm_mul_ps(z, _mm_set1_ps(job->m[i][2])), _mm_set1_ps(job->m[i][3]))); _mm_store_ps(a->n[i], r[i]); }
	return (_mm_movemask_ps(_mm_add_ps(r[0], r[2])) & 7) != 7 && (_mm_movemask_ps(_mm_sub_ps(r[2], r[0])) & 7) != 7 && (_mm_movemask_ps(_mm_add_ps(r[1], r[2])) & 7) != 7 && (_mm_movemask_ps(_mm_sub_ps(r[2], r[1])) & 7) != 7 && (_mm_movemask_ps(r[2]) & 7) != 7;
}
/* small in the picture, or it lies inside the rectangle already: then take the whole triangle, cutting it would hardly make the rectangle smaller. slices need the shape */
static __forceinline boolean lamp_whole(lamp_shape const *a, float small)
{
	float const *x = a->n[0], *y = a->n[1], *w = a->n[2]; float *r = lamp_rect; __m128 q, u, v, low, high; float b[4]; int i;

	if (!(w[0] > .004f && w[1] > .004f && w[2] > .004f)) return FALSE;
	q = _mm_div_ps(_mm_set1_ps(1.f), _mm_setr_ps(w[0], w[1], w[2], w[2])); u = _mm_mul_ps(_mm_setr_ps(x[0], x[1], x[2], x[2]), q); v = _mm_mul_ps(_mm_setr_ps(y[0], y[1], y[2], y[2]), q);
	low = _mm_min_ps(_mm_unpacklo_ps(u, v), _mm_unpackhi_ps(u, v)); high = _mm_max_ps(_mm_unpacklo_ps(u, v), _mm_unpackhi_ps(u, v));		/* x y x y */
	low = _mm_min_ps(low, _mm_movehl_ps(low, low)); high = _mm_max_ps(high, _mm_movehl_ps(high, high));
	low = _mm_max_ps(low, _mm_set1_ps(-1.f)); high = _mm_min_ps(high, _mm_set1_ps(1.f)); _mm_storeu_ps(b, _mm_movelh_ps(low, high));
	if ((b[2] - b[0]) * (b[3] - b[1]) > small) return FALSE;
	if (b[0] < r[0]) r[0] = b[0]; if (b[1] < r[1]) r[1] = b[1]; if (b[2] > r[2]) r[2] = b[2]; if (b[3] > r[3]) r[3] = b[3];
	if (port_left_count >= 0)
	{
		if (port_left_count + 3 > LAMP_LEFT) port_left_count = -1;
		else for (i = 0; i < 3; i++) { port_left[port_left_count][0] = x[i] / w[i]; port_left[port_left_count][1] = y[i] / w[i]; port_left_last[port_left_count++] = i == 2; }
	}
	return TRUE;
}
static void lamp_begin(boolean slices) { lamp_rect[0] = lamp_rect[1] = 1e9f; lamp_rect[2] = lamp_rect[3] = -1e9f; port_left_count = slices ? 0 : -1; }

#ifndef LAMP_POINTS
#define LAMP_POINTS 10000.f		/* larger ones are cut */
#endif
#define LAMP_SMALL (4.f * LAMP_POINTS / (854.f * 480.f))		/* the picture is 2 x 2 */

#include "port/world/light_parts.h"
#include "port/world/light_lists.h"
static long lamp_lit_list(long light, boolean specular, long *surfaces, long count)
{
	struct lamp_job job; struct lamp_walk walk, adding; struct lamp_edges edges; struct lamp_four four; lamp_shape one, two; __m128 back[3], eye[3], away, scale, reach1, step1, step2, step3, much1, much2, much3; long left = 0, index; int in; boolean unusual = FALSE;

	lamp_ready = 0;
	if (count <= 0 || !lamp_light_job(light, specular, count, &job) || !lamp_table_ready()) return count;
	lamp_begin(job.slices); lamp_walk_set(&walk); lamp_walk_set(&adding); lamp_edges_set(&job, &edges);
	for (in = 0; in < 3; in++) { back[in] = _mm_set1_ps(job.light[in]); eye[in] = _mm_set1_ps(job.eye[in] + job.light[in]); }
	away = _mm_set1_ps(job.away); scale = _mm_set1_ps(job.radius * job.lens);
	/* 1.08 radii (1.21 where the mipmaps are blended), 1.21 below a size of 16 ways squared, 1.44 below half of that, 1.95 below a quarter. All in units in which the steps take .1 % of the size */
	{
		float one = 1000.f * job.radius / (16.f * job.away * job.away);
		scale = _mm_mul_ps(scale, _mm_set1_ps(one)); one *= 16.f * job.away * job.away;
		reach1 = _mm_set1_ps((specular ? 1.21f : 1.08f) * job.radius); much1 = _mm_set1_ps(specular ? 0.f : .13f * job.radius); much2 = _mm_set1_ps(.23f * job.radius); much3 = _mm_set1_ps(.51f * job.radius);
		step1 = _mm_set1_ps(one * 1.001f); step2 = _mm_set1_ps(one * .501f); step3 = _mm_set1_ps(one * .251f);
	}
	for (index = 0; (in = lamp_fill(&adding, surfaces, index, count, &four)); index += 4)
	{
		__m128 over = _mm_sub_ps(four.d, LAMP_ALONG(four.n, eye)), high = _mm_sub_ps(LAMP_ALONG(four.n, back), four.d), s, reach, out, x, y, z, m; float reaches[4], highs[4]; long numbers[4];

		/* over: how far the eye is in front; below zero it is seen from behind and the chip does not draw it.
		   reach: how far the light's fading texture reaches: 1.073 radii, more from the smaller mipmaps. So many of its points (32 for two radii) lie side by side in one pixel at worst.
		   Past the third mipmap: the box that was always cut out, 1.125 radii to each side */
		s = _mm_mul_ps(_mm_min_ps(over, away), scale);		/* each step nearly a comparison, and never too small */
		#define LAMP_STEP(at, much) reach = _mm_add_ps(reach, _mm_min_ps(much, _mm_max_ps(_mm_sub_ps(at, s), _mm_setzero_ps())))
		reach = reach1; LAMP_STEP(step1, much1); LAMP_STEP(step2, much2); LAMP_STEP(step3, much3);
		#undef LAMP_STEP
		x = _mm_sub_ps(four.c[0], back[0]); y = _mm_sub_ps(four.c[1], back[1]); z = _mm_sub_ps(four.c[2], back[2]); m = _mm_add_ps(reach, four.r);
		out = _mm_min_ps(_mm_min_ps(_mm_add_ps(over, _mm_set1_ps(.0005f)), _mm_sub_ps(reach, high)), _mm_min_ps(_mm_add_ps(reach, high), _mm_sub_ps(_mm_mul_ps(m, m), _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)))));		/* no comparisons: this compiler takes them apart */
		in &= ~_mm_movemask_ps(out);
		if (!in) continue;
		in &= ~_mm_movemask_ps(lamp_beyond(&edges, &four));
		if (!in) continue;
		_mm_storeu_ps(reaches, reach); _mm_storeu_ps(highs, high); memcpy(numbers, surfaces + index, (count - index < 4 ? count - index : 4) * sizeof(long));		/* what is left is written over them */
		for (; in; in &= in - 1)
		{
			int k = __builtin_ctz(in), corners = 3, j; struct lamp_corner const *c[3]; lamp_shape *a = &one, *b = &two; float reach = reaches[k], high = highs[k], rise[3], around; __m128 p0, p1, p2, e0, e1, n, u, v, p[3]; boolean steep = FALSE; float square, r2;

			if (!lamp_corners(&walk, numbers[k], c)) { unusual = TRUE; surfaces[left++] = numbers[k]; continue; }
			if (!lamp_place(&job, c, a, p)) continue;
			for (j = 0; j < 3; j++) { __m128 q = _mm_sub_ps(p[j], back[j]); __m128 h = _mm_set1_ps(reach); if ((_mm_movemask_ps(_mm_sub_ps(h, q)) & 7) == 7 || (_mm_movemask_ps(_mm_add_ps(h, q)) & 7) == 7) break; }
			if (j < 3) continue;		/* beside the ball */
			p0 = _mm_sub_ps(_mm_loadu_ps(&c[0]->position.x), _mm_loadu_ps(job.light)); p1 = _mm_sub_ps(_mm_loadu_ps(&c[1]->position.x), _mm_loadu_ps(job.light)); p2 = _mm_sub_ps(_mm_loadu_ps(&c[2]->position.x), _mm_loadu_ps(job.light));		/* the fourth number is of no use */
			if (!specular && (high < 0.f || (walk.flat && job.faint > 0.f)))
			{
				__m128 normal[3]; float best; boolean faint = walk.flat && job.faint > 0.f;
				for (j = 0; j < 3; j++) normal[j] = lamp_unpack(c[j]->normal);
				rise[0] = -lamp_dot(p0, normal[0]); rise[1] = -lamp_dot(p1, normal[1]); rise[2] = -lamp_dot(p2, normal[2]);
				best = MAX(rise[0], MAX(rise[1], rise[2]));
				if (best <= 0.f && (faint || best < -.01f * reach)) continue;		/* lit from behind */
				if (faint && best < job.faint * reach && lamp_dot(normal[0], normal[1]) > .95f && lamp_dot(normal[0], normal[2]) > .95f && lamp_dot(normal[1], normal[2]) > .95f)		/* else the way through the triangle is not what it seems */
				{
					__m128 t0 = lamp_unpack(c[0]->tangent), t1 = lamp_unpack(c[1]->tangent), t2 = lamp_unpack(c[2]->tangent);
					if (lamp_dot(t0, t1) > .95f && lamp_dot(t0, t2) > .95f && lamp_dot(t1, t2) > .95f)
					{ steep = TRUE; reach = best / job.faint; if (high >= reach || high <= -reach) continue; }
				}
			}
			if (!steep && lamp_whole(a, LAMP_SMALL)) goto keep;
			e0 = _mm_sub_ps(p1, p0); e1 = _mm_sub_ps(p2, p0); n = lamp_cross(e0, e1); square = lamp_dot(n, n);
			if (!(square > 1e-10f)) goto view;
			r2 = reach * reach;
			if (!steep && lamp_dot(p0, p0) <= r2 && lamp_dot(p1, p1) <= r2 && lamp_dot(p2, p2) <= r2) goto view;
			/* in the triangle's plane the ball is a disc around the point below the light: rows 3 and 4 are the place in the plane from there */
			around = r2 - high * high; around = (around > 0.f ? 1.f / lamp_root(around) : 0.f) * 1.001f + .001f;
			n = _mm_mul_ps(n, _mm_set1_ps(lamp_root(square))); u = _mm_mul_ps(e0, _mm_set1_ps(lamp_root(lamp_dot(e0, e0)))); v = lamp_cross(n, u);
			a->n[3][0] = lamp_dot(p0, u); a->n[3][1] = lamp_dot(p1, u); a->n[3][2] = lamp_dot(p2, u); a->n[3][3] = 0.f;
			a->n[4][0] = lamp_dot(p0, v); a->n[4][1] = lamp_dot(p1, v); a->n[4][2] = lamp_dot(p2, v); a->n[4][3] = 0.f;
			if (steep) { a->n[5][0] = rise[0] + 1e-4f; a->n[5][1] = rise[1] + 1e-4f; a->n[5][2] = rise[2] + 1e-4f; a->n[5][3] = 0.f; }
			/* row 5: how high the light stands over the wall, as the shading sees it, a straight function of the place. It must be at least faint times the way to the light, and that is at least the way along any direction */
			#define LAMP_WAY(i, X, j, Y) if (!(corners = lamp_between(&a, &b, corners, 5 + steep, i, X, j, Y, -around, around))) continue; if (steep && !(corners = lamp_within(&a, &b, corners, 6, i, job.faint * (X), j, job.faint * (Y), 5, 1.f))) continue;
			LAMP_WAY(3, 1.f, 4, 0.f) LAMP_WAY(4, 1.f, 4, 0.f) LAMP_WAY(3, .70711f, 4, .70711f) LAMP_WAY(3, .70711f, 4, -.70711f)
			#undef LAMP_WAY
		view:
			if (!lamp_keep(&a, &b, corners)) continue;
		keep:
			surfaces[left++] = numbers[k];
		}
	}
	lamp_ready = left && !unusual ? 1 + job.slices : 0;
	return left;
}

/* seen: only asks whether there is one that counts; after the first the others are only looked at roughly */
/* The original draws the light of a flashlight in the player's hand over everything in view. Here the surfaces in view that it can reach, in order. NONE: not known, or too many */
static long lamp_hand_list(long light, boolean specular, long *surfaces, long most)
{
	extern int lamp_hand_reach(long light_index, int specular, float *ball, float *plane);
	float ball[4], plane[4]; struct lamp_walk adding; struct lamp_four four; long some[64], count = 0, left = 0, word, words = (global_structure_bsp_get()->surfaces.count + LONG_BITS - 1) >> LONG_BITS_BITS, i; int in, k; __m128 b[4], p[4];

	if (!lamp_hand_reach(light, specular, ball, plane) || !lamp_table_ready()) return NONE;
	lamp_walk_set(&adding);
	for (k = 0; k < 4; k++) { b[k] = _mm_set1_ps(ball[k]); p[k] = _mm_set1_ps(plane[k]); }
	for (word = 0; word <= words; word++)
	{
		unsigned long bits = word < words ? render.environment_surface_flags[word] : 0;
		if (count > 32 || word == words)
		{
			for (i = 0; (in = lamp_fill(&adding, some, i, count, &four)); i += 4)
			{
				__m128 x = _mm_sub_ps(four.c[0], b[0]), y = _mm_sub_ps(four.c[1], b[1]), z = _mm_sub_ps(four.c[2], b[2]), m = _mm_add_ps(four.r, b[3]), out;
				out = _mm_min_ps(_mm_sub_ps(_mm_mul_ps(m, m), _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z))), _mm_sub_ps(_mm_add_ps(p[3], four.r), LAMP_ALONG(four.c, p)));
				in &= ~_mm_movemask_ps(out);
				if (left + 4 > most) return NONE;
				for (; in; in &= in - 1) surfaces[left++] = some[i + __builtin_ctz(in)];
			}
			count = 0;
		}
		for (; bits; bits &= bits - 1) some[count++] = word * LONG_BITS + __builtin_ctzl(bits);
	}
	return left;
}

static long lamp_shaded_list(long *surfaces, long count, boolean known, boolean seen)
{
	struct lamp_job job; struct lamp_walk walk, adding; struct lamp_edges edges; struct lamp_four four; lamp_shape one, two; float add[10], r, more; __m128 back[3], way[3][3], low[5], high[5]; long left = 0, index; int i, in, tests; boolean unusual = FALSE;

	lamp_ready = 0;
	if (count <= 0 || !lamp_matrix || !lamp_shadow_job(&job) || !lamp_table_ready()) return count;
	r = lamp_radius * 1.01f; more = lamp_radius * (4.f / 64.f);		/* the map has 128 points across; blurring and filtering reach less than two of them further */
	known = known && (lamp_shade & 1); tests = known ? 5 : 3;
	/* along up, forward, left, forward + left, forward - left */
	add[2] = add[3] = add[4] = add[5] = r; add[0] = lamp_radius * .5f; add[1] = lamp_radius * 4.f;
	if (known) { add[2] = MIN(r, more - lamp_reach[0]); add[3] = MIN(r, lamp_reach[1] + more); add[4] = MIN(r, more - lamp_reach[2]); add[5] = MIN(r, lamp_reach[3] + more); more *= 1.4143f; add[6] = more - lamp_reach[4]; add[7] = lamp_reach[5] + more; add[8] = more - lamp_reach[6]; add[9] = lamp_reach[7] + more; }
	for (i = 0; i < 3; i++) { real_vector3d const *d = i == 0 ? &lamp_matrix->up : i == 1 ? &lamp_matrix->forward : &lamp_matrix->left; way[i][0] = _mm_set1_ps(d->i); way[i][1] = _mm_set1_ps(d->j); way[i][2] = _mm_set1_ps(d->k); }
	for (i = 0; i < tests; i++) { low[i] = _mm_set1_ps(-add[2*i]); high[i] = _mm_set1_ps(add[2*i + 1]); }
	back[0] = _mm_set1_ps(lamp_matrix->position.x); back[1] = _mm_set1_ps(lamp_matrix->position.y); back[2] = _mm_set1_ps(lamp_matrix->position.z);
	lamp_begin(job.slices && !seen); lamp_walk_set(&walk); lamp_walk_set(&adding); lamp_edges_set(&job, &edges);
	for (index = 0; (in = lamp_fill(&adding, surfaces, index, count, &four)); index += 4)
	{
		__m128 p[3], q[5], out = _mm_set1_ps(1.f), r = four.r; long numbers[4];

		for (i = 0; i < 3; i++) p[i] = _mm_sub_ps(four.c[i], back[i]);
		for (i = 0; i < 3; i++) q[i] = LAMP_ALONG(p, way[i]);
		if (known) { q[3] = _mm_add_ps(q[1], q[2]); q[4] = _mm_sub_ps(q[1], q[2]); }
		for (i = 0; i < tests; i++) { if (i == 3) r = _mm_mul_ps(r, _mm_set1_ps(1.4143f)); out = _mm_min_ps(out, _mm_min_ps(_mm_sub_ps(_mm_add_ps(q[i], r), low[i]), _mm_sub_ps(high[i], _mm_sub_ps(q[i], r)))); }
		in &= ~_mm_movemask_ps(out);
		if (!in) continue;
		in &= ~_mm_movemask_ps(lamp_beyond(&edges, &four));
		if (!in) continue;
		memcpy(numbers, surfaces + index, (count - index < 4 ? count - index : 4) * sizeof(long));		/* what is left is written over them */
		for (; in; in &= in - 1)
		{
			int k = __builtin_ctz(in), corners = 3, j; lamp_shape *a = &one, *b = &two; struct lamp_corner const *c[3]; __m128 p[3], q[5];

			if (seen && left) { surfaces[left++] = numbers[k]; continue; }
			if (!lamp_corners(&walk, numbers[k], c)) { unusual = TRUE; surfaces[left++] = numbers[k]; continue; }
			if (!lamp_place(&job, c, a, p)) continue;
			for (j = 0; j < 3; j++) p[j] = _mm_sub_ps(p[j], back[j]);
			for (j = 0; j < 3; j++) q[j] = LAMP_ALONG(p, way[j]);
			if (known) { q[3] = _mm_add_ps(q[1], q[2]); q[4] = _mm_sub_ps(q[1], q[2]); }
			for (j = 0; j < tests; j++) if ((_mm_movemask_ps(_mm_sub_ps(q[j], low[j])) & 7) == 7 || (_mm_movemask_ps(_mm_sub_ps(high[j], q[j])) & 7) == 7) break;
			if (j < tests) continue;
			if (!seen && lamp_whole(a, LAMP_SMALL)) { surfaces[left++] = numbers[k]; continue; }
			for (j = 0; j < 3; j++) _mm_store_ps(a->n[3 + j], q[j]);
			for (j = 0; j < tests && corners; j++) corners = j < 3 ? lamp_between(&a, &b, corners, 6, 3 + j, 1.f, 3, 0.f, -add[2*j], add[2*j + 1]) : lamp_between(&a, &b, corners, 6, 4, 1.f, 5, j == 3 ? 1.f : -1.f, -add[2*j], add[2*j + 1]);
			if (corners && lamp_keep(&a, &b, corners)) surfaces[left++] = numbers[k];
		}
	}
	lamp_ready = left && !unusual ? 1 + job.slices : 0;
	return left;
}
/* Shadows that stand still. Two of three do (parked ships, soldiers behind cover, bodies), and then the surfaces of the level near them are the same in every picture, only not the ones that are visible.
   So when a shadow is found where it was in the picture before, all surfaces near it are gathered once, visible or not, as words of 32 bits (numbers side by side lie side by side in the level). From then on
   the visible ones of them are the list, as the game would gather it. Each is looked at once: what does not reach into the shadow's box leaves the list for good. 34 KB. */
#ifndef LAMP_WORDS_
#define LAMP_WORDS_ 3000
#endif
enum { LAMP_STILL = 32, LAMP_WORDS = LAMP_WORDS_ };
extern unsigned long lamp_gather_all;		/* structure_visibility.c: ~0 takes surfaces that are not visible too */
static struct lamp_still { long object, bsp_mark; real_matrix4x3 matrix; real radius; short first, count; } lamp_still[LAMP_STILL];		/* count: words, 0: not gathered yet, NONE: too many */
static unsigned long lamp_word_bits[LAMP_WORDS], lamp_word_new[LAMP_WORDS]; static unsigned short lamp_word_number[LAMP_WORDS]; static long lamp_words_used, lamp_words_full;		/* new: not looked at yet */
static long lamp_level_mark, lamp_shadow_object; static struct lamp_still *lamp_shadow_still;

static long lamp_level(void)		/* another number for every level, or part of one, that is loaded */
{
	struct structure_bsp *bsp = global_structure_bsp_get(); static struct structure_bsp *last; static long marks;

	if (last != bsp || !lamp_level_mark || bsp->render_unused[2] != lamp_level_mark) { last = bsp; lamp_level_mark = bsp->render_unused[2] = 0x6c357000 + (++marks & 0xfff); }
	return lamp_level_mark;
}
struct lamp_box { __m128 back[3], way[3][3], low[3], high[3]; float from[3], to[3]; };
#include "port/world/shadow_surfaces.h"
#include "port/world/shadow_boxes.h"
/* a shadow begins. TRUE: the surfaces near it are known */
boolean lamp_shadow_of(long object, real_matrix4x3 const *matrix, real radius)
{
	struct lamp_still *s = &lamp_still[object & LAMP_STILL - 1]; long mark = lamp_level();

	lamp_matrix = matrix; lamp_radius = radius; lamp_kept_count = -1; lamp_large = TRUE; lamp_shadow_still = NULL; shadow_near_now = NULL; shadow_box_now = NONE;
	if (!(lamp_shade & 16)) return FALSE;
	if (port_opt[O_shadow_boxes] && port_opt[O_quick_lists]) return shadow_box_of(s, object, matrix, radius, mark);
	if (s->object == object && s->bsp_mark == mark && !memcmp(&s->radius, &radius, sizeof radius) && !memcmp(&s->matrix, matrix, sizeof *matrix)) { if (s->count != NONE) lamp_shadow_still = s; return s->count > 0; }
	s->object = object; s->bsp_mark = mark; s->matrix = *matrix; s->radius = radius; s->count = 0;
	return port_opt[O_shadow_surfaces] & 1 && shadow_near_begin(object, matrix, radius, mark);
}
/* no longer the shadow that lamp_shadow_of was told about */
void lamp_shadow_over(void) { lamp_matrix = NULL; lamp_kept_count = -1; lamp_shadow_still = NULL; shadow_near_now = NULL; shadow_box_now = NONE; }
boolean lamp_shadow_listed(void) { return lamp_kept_count >= 0; }

static void lamp_still_make(struct lamp_still *s, long const *surfaces, long count)
{
	long i, n;

	for (i = 0, n = lamp_words_used - 1; i < count; i++)
	{
		long word = surfaces[i] >> 5;
		if (!i || lamp_word_number[n] != word)
		{
			if (++n >= LAMP_WORDS)
			{	/* no more room: all over again in the next picture, but not all the time. Else this one is done the old way as long as it stands still */
				if (lamp_words_used && (!lamp_words_full || (unsigned long)(render.scene_index - lamp_words_full) >= 60))
				{
					lamp_words_full = render.scene_index ? render.scene_index : 1; lamp_words_used = 0;
					for (i = 0; i < LAMP_STILL; i++) if (lamp_still[i].count > 0) lamp_still[i].count = 0;
				}
				else s->count = NONE;
				return;
			}
			lamp_word_number[n] = word; lamp_word_bits[n] = 0;
		}
		lamp_word_bits[n] |= 1ul << (surfaces[i] & 31);
	}
	s->first = lamp_words_used; s->count = n + 1 - lamp_words_used; lamp_words_used = n + 1;
	for (i = 0; i < s->count; i++) lamp_word_new[s->first + i] = lamp_word_bits[s->first + i];
}
static void lamp_box_set(struct lamp_box *b)		/* of the shadow: along up, forward, left */
{
	int i;
	for (i = 0; i < 3; i++)
	{
		real_vector3d const *d = i == 0 ? &lamp_matrix->up : i == 1 ? &lamp_matrix->forward : &lamp_matrix->left;
		b->way[i][0] = _mm_set1_ps(d->i); b->way[i][1] = _mm_set1_ps(d->j); b->way[i][2] = _mm_set1_ps(d->k); b->back[i] = _mm_set1_ps((&lamp_matrix->position.x)[i]);
		b->from[i] = lamp_radius * (i ? -1.01f : -.51f); b->to[i] = lamp_radius * (i ? 1.01f : 4.04f); b->low[i] = _mm_set1_ps(b->from[i]); b->high[i] = _mm_set1_ps(b->to[i]);
	}
}
/* 0: the triangle does not reach into the box (only if asked: box), 2: some of it is in the box and in view (only if asked: view), 1: else */
static __attribute__((noinline)) int lamp_reaches(struct lamp_job const *job, struct lamp_box const *b, struct lamp_corner const **c, boolean box, boolean view)
{
	lamp_shape one, two, *a = &one, *o = &two; __m128 p[3], q[3]; int j, corners = 3; boolean placed = lamp_place(job, c, a, p);

	if (!placed) view = FALSE;
	if (!box && !view) return 1;
	for (j = 0; j < 3; j++) p[j] = _mm_sub_ps(p[j], b->back[j]);
	for (j = 0; j < 3; j++)
	{
		q[j] = LAMP_ALONG(p, b->way[j]);
		if ((_mm_movemask_ps(_mm_sub_ps(q[j], b->low[j])) & 7) == 7 || (_mm_movemask_ps(_mm_sub_ps(b->high[j], q[j])) & 7) == 7) return 0;
	}
	for (j = 0; j < 3; j++) _mm_store_ps(a->n[3 + j], q[j]);
	for (j = 0; j < 3; j++) if (!(corners = lamp_between(&a, &o, corners, 6, 3 + j, 1.f, 3, 0.f, b->from[j], b->to[j]))) return 0;
	return view && lamp_keep(&a, &o, corners) ? 2 : 1;
}
static __attribute__((noinline)) void lamp_still_gather(struct lamp_still *s, real_point3d const *centre, real radius, real_rectangle3d const *box, short plane_count, real_plane3d const *planes)
{
	long surfaces[MAXIMUM_RENDERED_SURFACES_PER_SHADOW], count;

	lamp_gather_all = ~0ul; count = structure_visibility_build_surfaces(surfaces, MAXIMUM_RENDERED_SURFACES_PER_SHADOW, centre, radius, box, plane_count, planes, 0, NULL); lamp_gather_all = 0;
	if (count > 0 && count < MAXIMUM_RENDERED_SURFACES_PER_SHADOW) lamp_still_make(s, surfaces, count); else s->count = NONE;
}
/* Before a shadow's object is drawn: the visible surfaces near it, kept for structure_render_shadow. FALSE: none of them is in view and in the shadow's box. box and planes are not needed if the surfaces are known */
boolean lamp_shadow_seen(real_point3d const *centre, real radius, real_rectangle3d const *box, short plane_count, real_plane3d const *planes)
{
	struct lamp_job job; struct lamp_walk walk; long count = 0, i; boolean look = lamp_shadow_view(&job) && surface_run_count != NONE, seen = !look || !(lamp_shade & 4); struct lamp_still *s = lamp_shadow_still; struct lamp_box box5;

	if (look || shadow_near_now || shadow_box_now != NONE) lamp_box_set(&box5);
	if (look)
	{
		 lamp_begin(FALSE);
		lamp_walk_set(&walk);
	}
	if (s && !s->count) lamp_still_gather(s, centre, radius, box, plane_count, planes);
	if (s && s->count > 0)
	{
		unsigned long const *flags = render.environment_surface_flags; long n = s->first, last = n + s->count;

		for (; n < last; n++)
		{
			unsigned long bits = flags[lamp_word_number[n]] & lamp_word_bits[n], fresh;
			if (!bits) continue;
			fresh = look ? lamp_word_new[n] & bits : 0; lamp_word_new[n] &= ~fresh;
			for (; bits; bits &= bits - 1)
			{
				int bit = __builtin_ctzl(bits); long surface = lamp_word_number[n] * 32 + bit; struct lamp_corner const *c[3];

				if (fresh >> bit & 1 || !seen)
				{
					int is = lamp_corners(&walk, surface, c) ? lamp_reaches(&job, &box5, c, fresh >> bit & 1, !seen) : 3;
					if (!is) { lamp_word_bits[n] &= ~(1ul << bit); continue; }
					if (is > 1) seen = TRUE;
				}
				if (count >= LAMP_KEPT) return TRUE;		/* too many to keep: the old way */
				lamp_kept[count++] = surface;
			}
		}
		lamp_kept_count = count;
		return seen;
	}
	if (shadow_box_now != NONE) { if (!look) return TRUE; count = shadow_box_surfaces(&job, &box5, lamp_kept, LAMP_KEPT); if (!count) return FALSE; }
	else if (shadow_near_now) { count = shadow_near_list(shadow_near_now, &box5, lamp_kept, LAMP_KEPT); if (!count) return FALSE; }
	else count = structure_visibility_build_surfaces(lamp_kept, LAMP_KEPT, centre, radius, box, plane_count, planes, 0, NULL);
	if (count >= LAMP_KEPT) return TRUE;
	lamp_kept_count = count;
	for (i = 0; i < count && !seen; i++)
	{
		struct lamp_corner const *c[3];
		seen = !lamp_corners(&walk, lamp_kept[i], c) || lamp_reaches(&job, &box5, c, FALSE, TRUE) > 1;
	}
	return seen;
}
