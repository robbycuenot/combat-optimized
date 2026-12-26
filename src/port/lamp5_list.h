/* Which triangles does a moving light or a shadow really change, and where in the picture? Included by structure_render.c.
   Surfaces that cannot change a pixel leave the list before their triangles are copied; what is left of the others (inside the light's ball or the shadow's box, and in view)
   goes to port_left[] for the rectangle or the slices that port_box_clip (clip.h) sets. */
#include "prof.h"
#include "lamp5_job.h"
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
extern int lamp5_shadow_large(struct lamp5_job const *job, real_matrix4x3 const *matrix, float radius);
int lamp5_shade;		/* option lamp5_shade as it was when the shadow being made began */
int lamp5_large = TRUE;		/* the shadow being made covers much of the picture */
extern int lamp5_light_job(long light_index, int specular, long count, struct lamp5_job *job), lamp5_shadow_job(struct lamp5_job *job), lamp5_shadow_view(struct lamp5_job *job), lamp5_ready, lamp5_reach_known;
extern float lamp5_reach[8], lamp5_rect[4], port_left[][2]; extern unsigned char port_left_last[]; extern int port_left_count;
enum { LAMP5_LEFT = 768 /* PORT_LEFT */, LAMP5_KEPT = 1024 };
static long lamp5_kept[LAMP5_KEPT], lamp5_kept_count = -1; static real_matrix4x3 const *lamp5_matrix; static real lamp5_radius;		/* of the shadow being made */
struct lamp5_corner { real_point3d position; unsigned long normal, binormal, tangent; real_point2d texcoord; };		/* environment_vertex_compressed */
/* what is left of a triangle, one row for each number of a corner: X, Y, W in the picture, then up to five of its own. a, b: two of them that are cut and copied in turn */
typedef struct { float n[8][20]; } lamp5_shape __attribute__((aligned(16)));

static __attribute__((noinline)) int lamp5_cut_through(lamp5_shape **shape, lamp5_shape **other, int count, int rows, int out, float const *d)
{
	lamp5_shape *a = *shape, *b = *other; int k, first, last, n, e, g, m;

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
static __attribute__((noinline)) int lamp5_cut(lamp5_shape **shape, lamp5_shape **other, int count, int rows, int i, float p, int j, float q, int g, float s, float r)
{
	lamp5_shape const *a = *shape; float d[20] __attribute__((aligned(16))); __m128 P = _mm_set1_ps(p), Q = _mm_set1_ps(q), T = _mm_set1_ps(s), O = _mm_set1_ps(r); int k, out = 0, all = (1 << count) - 1;

	for (k = 0; k < count; k += 4)
	{
		__m128 v = _mm_add_ps(_mm_add_ps(_mm_mul_ps(P, _mm_load_ps(&a->n[i][k])), _mm_mul_ps(Q, _mm_load_ps(&a->n[j][k]))), _mm_add_ps(_mm_mul_ps(T, _mm_load_ps(&a->n[g][k])), O));
		_mm_store_ps(&d[k], v); out |= _mm_movemask_ps(v) << k;
	}
	out &= all;
	if (!out) return count;
	if (out == all) return 0;
	return lamp5_cut_through(shape, other, count, rows, out, d);
}
static __attribute__((noinline)) int lamp5_cut_both(lamp5_shape **shape, lamp5_shape **other, int count, int rows, int i, float p, int j, float q, float low, float high)
{
	if (!(count = lamp5_cut(shape, other, count, rows, i, p, j, q, i, 0.f, -low))) return 0;
	return lamp5_cut(shape, other, count, rows, i, -p, j, -q, i, 0.f, high);
}
static __attribute__((noinline)) int lamp5_cut_sides(lamp5_shape **shape, lamp5_shape **other, int count, int rows, int i, float p, int j, float q, int g, float r)
{
	if (!(count = lamp5_cut(shape, other, count, rows, i, p, j, q, g, r, 0.f))) return 0;
	return lamp5_cut(shape, other, count, rows, i, -p, j, -q, g, r, 0.f);
}
/* keeps the part where low <= p * row i + q * row j <= high. Mostly nothing has to be cut, so both are looked at in one go */
static __forceinline int lamp5_between(lamp5_shape **shape, lamp5_shape **other, int count, int rows, int i, float p, int j, float q, float low, float high)
{
	lamp5_shape const *a = *shape; __m128 L = _mm_set1_ps(low), H = _mm_set1_ps(high); int k = 0, out = 0;		/* no comparisons: this compiler takes them apart */

	do
	{
		__m128 v = _mm_load_ps(&a->n[i][k]); if (p != 1.f) v = _mm_mul_ps(v, _mm_set1_ps(p)); if (q != 0.f) v = _mm_add_ps(v, _mm_mul_ps(_mm_load_ps(&a->n[j][k]), _mm_set1_ps(q)));
		out |= _mm_movemask_ps(_mm_min_ps(_mm_sub_ps(v, L), _mm_sub_ps(H, v))) << k; k += 4;
	}
	while (k < count);
	if (!(out & ((1 << count) - 1))) return count;
	return lamp5_cut_both(shape, other, count, rows, i, p, j, q, low, high);
}
/* keeps the part where |p * row i + q * row j| <= r * row g */
static __forceinline int lamp5_within(lamp5_shape **shape, lamp5_shape **other, int count, int rows, int i, float p, int j, float q, int g, float r)
{
	lamp5_shape const *a = *shape; int k = 0, out = 0;

	do
	{
		__m128 v = _mm_load_ps(&a->n[i][k]), w = _mm_load_ps(&a->n[g][k]); if (p != 1.f) v = _mm_mul_ps(v, _mm_set1_ps(p)); if (q != 0.f) v = _mm_add_ps(v, _mm_mul_ps(_mm_load_ps(&a->n[j][k]), _mm_set1_ps(q))); if (r != 1.f) w = _mm_mul_ps(w, _mm_set1_ps(r));
		out |= _mm_movemask_ps(_mm_min_ps(_mm_sub_ps(w, v), _mm_add_ps(w, v))) << k; k += 4;
	}
	while (k < count);
	if (!(out & ((1 << count) - 1))) return count;
	return lamp5_cut_sides(shape, other, count, rows, i, p, j, q, g, r);
}
/* cuts at the edges of the view and notes the rest. FALSE: nothing in view */
static __attribute__((noinline)) boolean lamp5_keep(lamp5_shape **shape, lamp5_shape **other, int count)
{
	lamp5_shape *a; int i;

	if (!(count = lamp5_between(shape, other, count, 3, 2, 1.f, 2, 0.f, .004f, 1e30f))) return FALSE;
	if (!(count = lamp5_within(shape, other, count, 3, 0, 1.f, 0, 0.f, 2, 1.f))) return FALSE;
	if (!(count = lamp5_within(shape, other, count, 3, 1, 1.f, 1, 0.f, 2, 1.f))) return FALSE;
	a = *shape;
	if (port_left_count >= 0 && port_left_count + count > LAMP5_LEFT) port_left_count = -1;		/* too many: only the rectangle */
	for (i = 0; i < count; i++)
	{
		float w = 1.f / a->n[2][i], x = a->n[0][i] * w, y = a->n[1][i] * w, *r = lamp5_rect;
		if (x < r[0]) r[0] = x; if (y < r[1]) r[1] = y; if (x > r[2]) r[2] = x; if (y > r[3]) r[3] = y;
		if (port_left_count >= 0) { port_left[port_left_count][0] = x; port_left[port_left_count][1] = y; port_left_last[port_left_count++] = i == count - 1; }
	}
	return TRUE;
}
static __forceinline float lamp5_dot(__m128 a, __m128 b)
{
	__m128 p = _mm_mul_ps(a, b); float f; p = _mm_add_ss(_mm_add_ss(p, _mm_shuffle_ps(p, p, 1)), _mm_movehl_ps(p, p)); _mm_store_ss(&f, p); return f;
}
static __forceinline __m128 lamp5_cross(__m128 a, __m128 b)
{
	__m128 c = _mm_sub_ps(_mm_mul_ps(a, _mm_shuffle_ps(b, b, 0xc9)), _mm_mul_ps(_mm_shuffle_ps(a, a, 0xc9), b)); return _mm_shuffle_ps(c, c, 0xc9);
}
static __forceinline float lamp5_root(float f)		/* 1 / root, good to 1 in 3000 */
{
	__m128 v = _mm_rsqrt_ss(_mm_set_ss(f)); _mm_store_ss(&f, v); return f;
}
static __forceinline __m128 lamp5_unpack(unsigned long q)
{
	return _mm_setr_ps(((long)(q << 21) >> 21) * (1.f / 1023.f), ((long)(q << 10) >> 21) * (1.f / 1023.f), ((long)q >> 22) * (1.f / 511.f), 0.f);
}
/* What is kept of a surface of the level, for as long as the level stays: its plane and the ball around it, in a table of 2048 places (68 KB, made when first needed). A look at these four at a time
   settles most surfaces, without a look at their corners. Level data never changes while it is loaded; the mark is in the level itself, so another one, or the same loaded again, does not have it. */
enum { LAMP5_PLACES = 2048 };
struct lamp5_kept_surface { float n[3], d, c[3], r; };		/* n * place = d; no plane: n is 0. r is huge if nothing is known about it */
static struct { struct lamp5_kept_surface *surface; unsigned short *tag; long mark; } lamp5_table;
static long lamp5_level(void);
struct lamp5_walk { struct structure_surface const *surfaces; struct surface_run const *run; char const *vertices; long limit; boolean flat, usual; };
static __forceinline void lamp5_walk_set(struct lamp5_walk *walk) { walk->surfaces = (struct structure_surface const *)global_structure_bsp_get()->surfaces.address; walk->run = surface_runs; walk->limit = -1; walk->vertices = NULL; walk->flat = walk->usual = FALSE; }
static __attribute__((noinline)) void lamp5_walk_on(struct lamp5_walk *walk, long surface)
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
static __forceinline boolean lamp5_corners(struct lamp5_walk *walk, long surface, struct lamp5_corner const **c)
{
	struct structure_surface const *s = walk->surfaces + surface; int i;

	if (surface >= walk->limit) lamp5_walk_on(walk, surface);
	if (!walk->usual) return FALSE;
	for (i = 0; i < 3; i++) c[i] = (struct lamp5_corner const *)walk->vertices + s->vertex_indices[i];
	return TRUE;
}
static __attribute__((noinline)) void lamp5_table_add(struct lamp5_walk *walk, long surface)
{
	struct lamp5_kept_surface *s = &lamp5_table.surface[surface & LAMP5_PLACES - 1]; struct lamp5_corner const *c[3]; float a[3], b[3], n[3], f, most = 0.f; int i, k;

	if (!lamp5_corners(walk, surface, c)) { memset(s, 0, sizeof(*s)); s->r = 1e30f; lamp5_table.tag[surface & LAMP5_PLACES - 1] = 0xffff; return; }		/* asked again next time */
	lamp5_table.tag[surface & LAMP5_PLACES - 1] = surface / LAMP5_PLACES;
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
static boolean lamp5_table_ready(void)
{
	struct structure_bsp *bsp = global_structure_bsp_get(); static boolean failed; long mark = lamp5_level();

	if (surface_run_count == NONE || failed || bsp->surfaces.count > LAMP5_PLACES * 0xfffe) return FALSE;
	if (!lamp5_table.surface)
	{
		char *p;
#if LAMP5_OFFCHECK		/* the offline check has no such call */
		static char room[LAMP5_PLACES * (sizeof(struct lamp5_kept_surface) + 2)] __attribute__((aligned(32))); p = room;
#else
		p = MmAllocateContiguousMemoryEx(LAMP5_PLACES * (sizeof(struct lamp5_kept_surface) + 2), 0, 0x3ffb000, 0x1000, 4);
#endif
		if (!p) { failed = TRUE; return FALSE; }
		lamp5_table.surface = (struct lamp5_kept_surface *)p; lamp5_table.tag = (unsigned short *)(p + LAMP5_PLACES * sizeof(struct lamp5_kept_surface));
	}
	if (lamp5_table.mark != mark)
	{
		lamp5_table.mark = mark;
		memset(lamp5_table.tag, 0xff, LAMP5_PLACES * 2);
	}
	return TRUE;
}
struct lamp5_four { __m128 n[3], d, c[3], r; };
/* the next four; the last ones stand there more than once. Returns which count, 0: no more */
static __forceinline int lamp5_fill(struct lamp5_walk *walk, long const *list, long index, long count, struct lamp5_four *four)
{
	float const *s[4]; int k, n = count - index; __m128 x, y, z, w; struct lamp5_kept_surface const *table = lamp5_table.surface; unsigned short const *tag = lamp5_table.tag;

	if (n <= 0) return 0;
	if (n > 4) n = 4;
	for (k = 0; k < n; k++)
	{
		unsigned long surface = list[index + k], place = surface & LAMP5_PLACES - 1;
		if (tag[place] != surface / LAMP5_PLACES) lamp5_table_add(walk, surface);
		s[k] = (float const *)&table[place];
	}
	for (; k < 4; k++) s[k] = s[0];
	if (index + 11 < count) for (k = 0; k < 4; k++) _mm_prefetch((char const *)&table[list[index + 8 + k] & LAMP5_PLACES - 1], _MM_HINT_T0);
	x = _mm_load_ps(s[0]); y = _mm_load_ps(s[1]); z = _mm_load_ps(s[2]); w = _mm_load_ps(s[3]); _MM_TRANSPOSE4_PS(x, y, z, w); four->n[0] = x; four->n[1] = y; four->n[2] = z; four->d = w;
	x = _mm_load_ps(s[0] + 4); y = _mm_load_ps(s[1] + 4); z = _mm_load_ps(s[2] + 4); w = _mm_load_ps(s[3] + 4); _MM_TRANSPOSE4_PS(x, y, z, w); four->c[0] = x; four->c[1] = y; four->c[2] = z; four->r = w;
	return (1 << n) - 1;
}
#define LAMP5_ALONG(v, w) _mm_add_ps(_mm_add_ps(_mm_mul_ps((v)[0], (w)[0]), _mm_mul_ps((v)[1], (w)[1])), _mm_mul_ps((v)[2], (w)[2]))
/* the edges of the view as planes: left, right, bottom, top, near */
struct lamp5_edges { __m128 n[5][3], d[5]; };
static void lamp5_edges_set(struct lamp5_job const *job, struct lamp5_edges *edges)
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
static __forceinline __m128 lamp5_beyond(struct lamp5_edges const *e, struct lamp5_four const *four)
{
	__m128 x = four->c[0], y = four->c[1], z = four->c[2], least = _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(e->n[0][0], x), _mm_mul_ps(e->n[0][1], y)), _mm_mul_ps(e->n[0][2], z)), e->d[0]);
	#define LAMP5_EDGE(k) least = _mm_min_ps(least, _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(e->n[k][0], x), _mm_mul_ps(e->n[k][1], y)), _mm_mul_ps(e->n[k][2], z)), e->d[k]));
	LAMP5_EDGE(1) LAMP5_EDGE(2) LAMP5_EDGE(3) LAMP5_EDGE(4)
	#undef LAMP5_EDGE
	return _mm_add_ps(least, four->r);
}
/* the first three rows: the corners in the picture. FALSE: all beyond one edge of it */
static __forceinline boolean lamp5_place(struct lamp5_job const *job, struct lamp5_corner const **c, lamp5_shape *a, __m128 *p)
{
	__m128 x = _mm_loadu_ps(&c[0]->position.x), y = _mm_loadu_ps(&c[1]->position.x), z = _mm_loadu_ps(&c[2]->position.x), w = z, r[3]; int i;

	_MM_TRANSPOSE4_PS(x, y, z, w); p[0] = x; p[1] = y; p[2] = z;
	for (i = 0; i < 3; i++) { r[i] = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, _mm_set1_ps(job->m[i][0])), _mm_mul_ps(y, _mm_set1_ps(job->m[i][1]))), _mm_add_ps(_mm_mul_ps(z, _mm_set1_ps(job->m[i][2])), _mm_set1_ps(job->m[i][3]))); _mm_store_ps(a->n[i], r[i]); }
	return (_mm_movemask_ps(_mm_add_ps(r[0], r[2])) & 7) != 7 && (_mm_movemask_ps(_mm_sub_ps(r[2], r[0])) & 7) != 7 && (_mm_movemask_ps(_mm_add_ps(r[1], r[2])) & 7) != 7 && (_mm_movemask_ps(_mm_sub_ps(r[2], r[1])) & 7) != 7 && (_mm_movemask_ps(r[2]) & 7) != 7;
}
/* small in the picture, or it lies inside the rectangle already: then take the whole triangle, cutting it would hardly make the rectangle smaller. slices need the shape */
static __forceinline boolean lamp5_whole(lamp5_shape const *a, float small)
{
	float const *x = a->n[0], *y = a->n[1], *w = a->n[2]; float *r = lamp5_rect; __m128 q, u, v, low, high; float b[4]; int i;

	if (!(w[0] > .004f && w[1] > .004f && w[2] > .004f)) return FALSE;
	q = _mm_div_ps(_mm_set1_ps(1.f), _mm_setr_ps(w[0], w[1], w[2], w[2])); u = _mm_mul_ps(_mm_setr_ps(x[0], x[1], x[2], x[2]), q); v = _mm_mul_ps(_mm_setr_ps(y[0], y[1], y[2], y[2]), q);
	low = _mm_min_ps(_mm_unpacklo_ps(u, v), _mm_unpackhi_ps(u, v)); high = _mm_max_ps(_mm_unpacklo_ps(u, v), _mm_unpackhi_ps(u, v));		/* x y x y */
	low = _mm_min_ps(low, _mm_movehl_ps(low, low)); high = _mm_max_ps(high, _mm_movehl_ps(high, high));
	low = _mm_max_ps(low, _mm_set1_ps(-1.f)); high = _mm_min_ps(high, _mm_set1_ps(1.f)); _mm_storeu_ps(b, _mm_movelh_ps(low, high));
	if ((b[2] - b[0]) * (b[3] - b[1]) > small) return FALSE;
	if (b[0] < r[0]) r[0] = b[0]; if (b[1] < r[1]) r[1] = b[1]; if (b[2] > r[2]) r[2] = b[2]; if (b[3] > r[3]) r[3] = b[3];
	if (port_left_count >= 0)
	{
		if (port_left_count + 3 > LAMP5_LEFT) port_left_count = -1;
		else for (i = 0; i < 3; i++) { port_left[port_left_count][0] = x[i] / w[i]; port_left[port_left_count][1] = y[i] / w[i]; port_left_last[port_left_count++] = i == 2; }
	}
	return TRUE;
}
static void lamp5_begin(boolean slices) { lamp5_rect[0] = lamp5_rect[1] = 1e9f; lamp5_rect[2] = lamp5_rect[3] = -1e9f; port_left_count = slices ? 0 : -1; }

#ifndef LAMP5_POINTS
#define LAMP5_POINTS 10000.f		/* larger ones are cut */
#endif
#define LAMP5_SMALL (4.f * LAMP5_POINTS / (854.f * 480.f))		/* the picture is 2 x 2 */

static long lamp5_lit_list(long light, boolean specular, long *surfaces, long count)
{
	struct lamp5_job job; struct lamp5_walk walk, adding; struct lamp5_edges edges; struct lamp5_four four; lamp5_shape one, two; __m128 back[3], eye[3], away, scale, reach1, step1, step2, step3, much1, much2, much3; long left = 0, index; int in; boolean unusual = FALSE;

	lamp5_ready = 0;
	if (count <= 0 || !lamp5_light_job(light, specular, count, &job) || !lamp5_table_ready()) return count;
	lamp5_begin(job.slices); lamp5_walk_set(&walk); lamp5_walk_set(&adding); lamp5_edges_set(&job, &edges);
	for (in = 0; in < 3; in++) { back[in] = _mm_set1_ps(job.light[in]); eye[in] = _mm_set1_ps(job.eye[in] + job.light[in]); }
	away = _mm_set1_ps(job.away); scale = _mm_set1_ps(job.radius * job.lens);
	/* 1.08 radii (1.21 where the mipmaps are blended), 1.21 below a size of 16 ways squared, 1.44 below half of that, 1.95 below a quarter. All in units in which the steps take .1 % of the size */
	{
		float one = 1000.f * job.radius / (16.f * job.away * job.away);
		scale = _mm_mul_ps(scale, _mm_set1_ps(one)); one *= 16.f * job.away * job.away;
		reach1 = _mm_set1_ps((specular ? 1.21f : 1.08f) * job.radius); much1 = _mm_set1_ps(specular ? 0.f : .13f * job.radius); much2 = _mm_set1_ps(.23f * job.radius); much3 = _mm_set1_ps(.51f * job.radius);
		step1 = _mm_set1_ps(one * 1.001f); step2 = _mm_set1_ps(one * .501f); step3 = _mm_set1_ps(one * .251f);
	}
	for (index = 0; (in = lamp5_fill(&adding, surfaces, index, count, &four)); index += 4)
	{
		__m128 over = _mm_sub_ps(four.d, LAMP5_ALONG(four.n, eye)), high = _mm_sub_ps(LAMP5_ALONG(four.n, back), four.d), s, reach, out, x, y, z, m; float reaches[4], highs[4]; long numbers[4];

		/* over: how far the eye is in front; below zero it is seen from behind and the chip does not draw it.
		   reach: how far the light's fading texture reaches: 1.073 radii, more from the smaller mipmaps. So many of its points (32 for two radii) lie side by side in one pixel at worst.
		   Past the third mipmap: the box that was always cut out, 1.125 radii to each side */
		s = _mm_mul_ps(_mm_min_ps(over, away), scale);		/* each step nearly a comparison, and never too small */
		#define LAMP5_STEP(at, much) reach = _mm_add_ps(reach, _mm_min_ps(much, _mm_max_ps(_mm_sub_ps(at, s), _mm_setzero_ps())))
		reach = reach1; LAMP5_STEP(step1, much1); LAMP5_STEP(step2, much2); LAMP5_STEP(step3, much3);
		#undef LAMP5_STEP
		x = _mm_sub_ps(four.c[0], back[0]); y = _mm_sub_ps(four.c[1], back[1]); z = _mm_sub_ps(four.c[2], back[2]); m = _mm_add_ps(reach, four.r);
		out = _mm_min_ps(_mm_min_ps(_mm_add_ps(over, _mm_set1_ps(.0005f)), _mm_sub_ps(reach, high)), _mm_min_ps(_mm_add_ps(reach, high), _mm_sub_ps(_mm_mul_ps(m, m), _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)))));		/* no comparisons: this compiler takes them apart */
		in &= ~_mm_movemask_ps(out);
		if (!in) continue;
		in &= ~_mm_movemask_ps(lamp5_beyond(&edges, &four));
		if (!in) continue;
		_mm_storeu_ps(reaches, reach); _mm_storeu_ps(highs, high); memcpy(numbers, surfaces + index, (count - index < 4 ? count - index : 4) * sizeof(long));		/* what is left is written over them */
		for (; in; in &= in - 1)
		{
			int k = __builtin_ctz(in), corners = 3, j; struct lamp5_corner const *c[3]; lamp5_shape *a = &one, *b = &two; float reach = reaches[k], high = highs[k], rise[3], around; __m128 p0, p1, p2, e0, e1, n, u, v, p[3]; boolean steep = FALSE; float square, r2;

			if (!lamp5_corners(&walk, numbers[k], c)) { unusual = TRUE; surfaces[left++] = numbers[k]; continue; }
			if (!lamp5_place(&job, c, a, p)) continue;
			for (j = 0; j < 3; j++) { __m128 q = _mm_sub_ps(p[j], back[j]); __m128 h = _mm_set1_ps(reach); if ((_mm_movemask_ps(_mm_sub_ps(h, q)) & 7) == 7 || (_mm_movemask_ps(_mm_add_ps(h, q)) & 7) == 7) break; }
			if (j < 3) continue;		/* beside the ball */
			p0 = _mm_sub_ps(_mm_loadu_ps(&c[0]->position.x), _mm_loadu_ps(job.light)); p1 = _mm_sub_ps(_mm_loadu_ps(&c[1]->position.x), _mm_loadu_ps(job.light)); p2 = _mm_sub_ps(_mm_loadu_ps(&c[2]->position.x), _mm_loadu_ps(job.light));		/* the fourth number is of no use */
			if (!specular && (high < 0.f || (walk.flat && job.faint > 0.f)))
			{
				__m128 normal[3]; float best; boolean faint = walk.flat && job.faint > 0.f;
				for (j = 0; j < 3; j++) normal[j] = lamp5_unpack(c[j]->normal);
				rise[0] = -lamp5_dot(p0, normal[0]); rise[1] = -lamp5_dot(p1, normal[1]); rise[2] = -lamp5_dot(p2, normal[2]);
				best = MAX(rise[0], MAX(rise[1], rise[2]));
				if (best <= 0.f && (faint || best < -.01f * reach)) continue;		/* lit from behind */
				if (faint && best < job.faint * reach && lamp5_dot(normal[0], normal[1]) > .95f && lamp5_dot(normal[0], normal[2]) > .95f && lamp5_dot(normal[1], normal[2]) > .95f)		/* else the way through the triangle is not what it seems */
				{
					__m128 t0 = lamp5_unpack(c[0]->tangent), t1 = lamp5_unpack(c[1]->tangent), t2 = lamp5_unpack(c[2]->tangent);
					if (lamp5_dot(t0, t1) > .95f && lamp5_dot(t0, t2) > .95f && lamp5_dot(t1, t2) > .95f)
					{ steep = TRUE; reach = best / job.faint; if (high >= reach || high <= -reach) continue; }
				}
			}
			if (!steep && lamp5_whole(a, LAMP5_SMALL)) goto keep;
			e0 = _mm_sub_ps(p1, p0); e1 = _mm_sub_ps(p2, p0); n = lamp5_cross(e0, e1); square = lamp5_dot(n, n);
			if (!(square > 1e-10f)) goto view;
			r2 = reach * reach;
			if (!steep && lamp5_dot(p0, p0) <= r2 && lamp5_dot(p1, p1) <= r2 && lamp5_dot(p2, p2) <= r2) goto view;
			/* in the triangle's plane the ball is a disc around the point below the light: rows 3 and 4 are the place in the plane from there */
			around = r2 - high * high; around = (around > 0.f ? 1.f / lamp5_root(around) : 0.f) * 1.001f + .001f;
			n = _mm_mul_ps(n, _mm_set1_ps(lamp5_root(square))); u = _mm_mul_ps(e0, _mm_set1_ps(lamp5_root(lamp5_dot(e0, e0)))); v = lamp5_cross(n, u);
			a->n[3][0] = lamp5_dot(p0, u); a->n[3][1] = lamp5_dot(p1, u); a->n[3][2] = lamp5_dot(p2, u); a->n[3][3] = 0.f;
			a->n[4][0] = lamp5_dot(p0, v); a->n[4][1] = lamp5_dot(p1, v); a->n[4][2] = lamp5_dot(p2, v); a->n[4][3] = 0.f;
			if (steep) { a->n[5][0] = rise[0] + 1e-4f; a->n[5][1] = rise[1] + 1e-4f; a->n[5][2] = rise[2] + 1e-4f; a->n[5][3] = 0.f; }
			/* row 5: how high the light stands over the wall, as the shading sees it, a straight function of the place. It must be at least faint times the way to the light, and that is at least the way along any direction */
			#define LAMP5_WAY(i, X, j, Y) if (!(corners = lamp5_between(&a, &b, corners, 5 + steep, i, X, j, Y, -around, around))) continue; if (steep && !(corners = lamp5_within(&a, &b, corners, 6, i, job.faint * (X), j, job.faint * (Y), 5, 1.f))) continue;
			LAMP5_WAY(3, 1.f, 4, 0.f) LAMP5_WAY(4, 1.f, 4, 0.f) LAMP5_WAY(3, .70711f, 4, .70711f) LAMP5_WAY(3, .70711f, 4, -.70711f)
			#undef LAMP5_WAY
		view:
			if (!lamp5_keep(&a, &b, corners)) continue;
		keep:
			surfaces[left++] = numbers[k];
		}
	}
	lamp5_ready = left && !unusual ? 1 + job.slices : 0;
	return left;
}

/* seen: only asks whether there is one that counts; after the first the others are only looked at roughly */
static long lamp5_shaded_list(long *surfaces, long count, boolean known, boolean seen)
{
	struct lamp5_job job; struct lamp5_walk walk, adding; struct lamp5_edges edges; struct lamp5_four four; lamp5_shape one, two; float add[10], r, more; __m128 back[3], way[3][3], low[5], high[5]; long left = 0, index; int i, in, tests; boolean unusual = FALSE;

	lamp5_ready = 0;
	if (count <= 0 || !lamp5_matrix || !lamp5_shadow_job(&job) || !lamp5_table_ready()) return count;
	r = lamp5_radius * 1.01f; more = lamp5_radius * (4.f / 64.f);		/* the map has 128 points across; blurring and filtering reach less than two of them further */
	known = known && (lamp5_shade & 1); tests = known ? 5 : 3;
	/* along up, forward, left, forward + left, forward - left */
	add[2] = add[3] = add[4] = add[5] = r; add[0] = lamp5_radius * .5f; add[1] = lamp5_radius * 4.f;
	if (known) { add[2] = MIN(r, more - lamp5_reach[0]); add[3] = MIN(r, lamp5_reach[1] + more); add[4] = MIN(r, more - lamp5_reach[2]); add[5] = MIN(r, lamp5_reach[3] + more); more *= 1.4143f; add[6] = more - lamp5_reach[4]; add[7] = lamp5_reach[5] + more; add[8] = more - lamp5_reach[6]; add[9] = lamp5_reach[7] + more; }
	for (i = 0; i < 3; i++) { real_vector3d const *d = i == 0 ? &lamp5_matrix->up : i == 1 ? &lamp5_matrix->forward : &lamp5_matrix->left; way[i][0] = _mm_set1_ps(d->i); way[i][1] = _mm_set1_ps(d->j); way[i][2] = _mm_set1_ps(d->k); }
	for (i = 0; i < tests; i++) { low[i] = _mm_set1_ps(-add[2*i]); high[i] = _mm_set1_ps(add[2*i + 1]); }
	back[0] = _mm_set1_ps(lamp5_matrix->position.x); back[1] = _mm_set1_ps(lamp5_matrix->position.y); back[2] = _mm_set1_ps(lamp5_matrix->position.z);
	lamp5_begin(job.slices && !seen); lamp5_walk_set(&walk); lamp5_walk_set(&adding); lamp5_edges_set(&job, &edges);
	for (index = 0; (in = lamp5_fill(&adding, surfaces, index, count, &four)); index += 4)
	{
		__m128 p[3], q[5], out = _mm_set1_ps(1.f), r = four.r; long numbers[4];

		for (i = 0; i < 3; i++) p[i] = _mm_sub_ps(four.c[i], back[i]);
		for (i = 0; i < 3; i++) q[i] = LAMP5_ALONG(p, way[i]);
		if (known) { q[3] = _mm_add_ps(q[1], q[2]); q[4] = _mm_sub_ps(q[1], q[2]); }
		for (i = 0; i < tests; i++) { if (i == 3) r = _mm_mul_ps(r, _mm_set1_ps(1.4143f)); out = _mm_min_ps(out, _mm_min_ps(_mm_sub_ps(_mm_add_ps(q[i], r), low[i]), _mm_sub_ps(high[i], _mm_sub_ps(q[i], r)))); }
		in &= ~_mm_movemask_ps(out);
		if (!in) continue;
		in &= ~_mm_movemask_ps(lamp5_beyond(&edges, &four));
		if (!in) continue;
		memcpy(numbers, surfaces + index, (count - index < 4 ? count - index : 4) * sizeof(long));		/* what is left is written over them */
		for (; in; in &= in - 1)
		{
			int k = __builtin_ctz(in), corners = 3, j; lamp5_shape *a = &one, *b = &two; struct lamp5_corner const *c[3]; __m128 p[3], q[5];

			if (seen && left) { surfaces[left++] = numbers[k]; continue; }
			if (!lamp5_corners(&walk, numbers[k], c)) { unusual = TRUE; surfaces[left++] = numbers[k]; continue; }
			if (!lamp5_place(&job, c, a, p)) continue;
			for (j = 0; j < 3; j++) p[j] = _mm_sub_ps(p[j], back[j]);
			for (j = 0; j < 3; j++) q[j] = LAMP5_ALONG(p, way[j]);
			if (known) { q[3] = _mm_add_ps(q[1], q[2]); q[4] = _mm_sub_ps(q[1], q[2]); }
			for (j = 0; j < tests; j++) if ((_mm_movemask_ps(_mm_sub_ps(q[j], low[j])) & 7) == 7 || (_mm_movemask_ps(_mm_sub_ps(high[j], q[j])) & 7) == 7) break;
			if (j < tests) continue;
			if (!seen && lamp5_whole(a, LAMP5_SMALL)) { surfaces[left++] = numbers[k]; continue; }
			for (j = 0; j < 3; j++) _mm_store_ps(a->n[3 + j], q[j]);
			for (j = 0; j < tests && corners; j++) corners = j < 3 ? lamp5_between(&a, &b, corners, 6, 3 + j, 1.f, 3, 0.f, -add[2*j], add[2*j + 1]) : lamp5_between(&a, &b, corners, 6, 4, 1.f, 5, j == 3 ? 1.f : -1.f, -add[2*j], add[2*j + 1]);
			if (corners && lamp5_keep(&a, &b, corners)) surfaces[left++] = numbers[k];
		}
	}
	lamp5_ready = left && !unusual ? 1 + job.slices : 0;
	return left;
}
/* Shadows that stand still. Two of three do (parked ships, soldiers behind cover, bodies), and then the surfaces of the level near them are the same in every picture, only not the ones that are visible.
   So when a shadow is found where it was in the picture before, all surfaces near it are gathered once, visible or not, as words of 32 bits (numbers side by side lie side by side in the level). From then on
   the visible ones of them are the list, as the game would gather it. Each is looked at once: what does not reach into the shadow's box leaves the list for good. 34 KB. */
#ifndef LAMP5_WORDS_
#define LAMP5_WORDS_ 3000
#endif
enum { LAMP5_STILL = 32, LAMP5_WORDS = LAMP5_WORDS_ };
extern unsigned long lamp5_gather_all;		/* structure_visibility.c: ~0 takes surfaces that are not visible too */
static struct lamp5_still { long object, bsp_mark; real_matrix4x3 matrix; real radius; short first, count; } lamp5_still[LAMP5_STILL];		/* count: words, 0: not gathered yet, NONE: too many */
static unsigned long lamp5_word_bits[LAMP5_WORDS], lamp5_word_new[LAMP5_WORDS]; static unsigned short lamp5_word_number[LAMP5_WORDS]; static long lamp5_words_used, lamp5_words_full;		/* new: not looked at yet */
static long lamp5_level_mark, lamp5_shadow_object; static struct lamp5_still *lamp5_shadow_still;

static long lamp5_level(void)		/* another number for every level, or part of one, that is loaded */
{
	struct structure_bsp *bsp = global_structure_bsp_get(); static struct structure_bsp *last; static long marks;

	if (last != bsp || !lamp5_level_mark || bsp->render_unused[2] != lamp5_level_mark) { last = bsp; lamp5_level_mark = bsp->render_unused[2] = 0x6c357000 + (++marks & 0xfff); }
	return lamp5_level_mark;
}
struct lamp5_box { __m128 back[3], way[3][3], low[3], high[3]; float from[3], to[3]; };
#include "vis7_near.h"
/* a shadow begins. TRUE: the surfaces near it are known */
boolean lamp5_shadow_of(long object, real_matrix4x3 const *matrix, real radius)
{
	struct lamp5_still *s = &lamp5_still[object & LAMP5_STILL - 1]; long mark = lamp5_level();

	lamp5_matrix = matrix; lamp5_radius = radius; lamp5_kept_count = -1; lamp5_large = TRUE; lamp5_shadow_still = NULL; vis7_now = NULL;
	if (!(lamp5_shade & 16)) return FALSE;
	if (s->object == object && s->bsp_mark == mark && !memcmp(&s->radius, &radius, sizeof radius) && !memcmp(&s->matrix, matrix, sizeof *matrix)) { if (s->count != NONE) lamp5_shadow_still = s; return s->count > 0; }
	s->object = object; s->bsp_mark = mark; s->matrix = *matrix; s->radius = radius; s->count = 0;
	return port_opt[O_vis7] & 1 && vis7_begin(object, matrix, radius, mark);
}
/* no longer the shadow that lamp5_shadow_of was told about */
void lamp5_shadow_over(void) { lamp5_matrix = NULL; lamp5_kept_count = -1; lamp5_shadow_still = NULL; vis7_now = NULL; }
boolean lamp5_shadow_listed(void) { return lamp5_kept_count >= 0; }

static void lamp5_still_make(struct lamp5_still *s, long const *surfaces, long count)
{
	long i, n;

	for (i = 0, n = lamp5_words_used - 1; i < count; i++)
	{
		long word = surfaces[i] >> 5;
		if (!i || lamp5_word_number[n] != word)
		{
			if (++n >= LAMP5_WORDS)
			{	/* no more room: all over again in the next picture, but not all the time. Else this one is done the old way as long as it stands still */
				if (lamp5_words_used && (!lamp5_words_full || (unsigned long)(render.scene_index - lamp5_words_full) >= 60))
				{
					lamp5_words_full = render.scene_index ? render.scene_index : 1; lamp5_words_used = 0;
					for (i = 0; i < LAMP5_STILL; i++) if (lamp5_still[i].count > 0) lamp5_still[i].count = 0;
				}
				else s->count = NONE;
				return;
			}
			lamp5_word_number[n] = word; lamp5_word_bits[n] = 0;
		}
		lamp5_word_bits[n] |= 1ul << (surfaces[i] & 31);
	}
	s->first = lamp5_words_used; s->count = n + 1 - lamp5_words_used; lamp5_words_used = n + 1;
	for (i = 0; i < s->count; i++) lamp5_word_new[s->first + i] = lamp5_word_bits[s->first + i];
}
static void lamp5_box_set(struct lamp5_box *b)		/* of the shadow: along up, forward, left */
{
	int i;
	for (i = 0; i < 3; i++)
	{
		real_vector3d const *d = i == 0 ? &lamp5_matrix->up : i == 1 ? &lamp5_matrix->forward : &lamp5_matrix->left;
		b->way[i][0] = _mm_set1_ps(d->i); b->way[i][1] = _mm_set1_ps(d->j); b->way[i][2] = _mm_set1_ps(d->k); b->back[i] = _mm_set1_ps((&lamp5_matrix->position.x)[i]);
		b->from[i] = lamp5_radius * (i ? -1.01f : -.51f); b->to[i] = lamp5_radius * (i ? 1.01f : 4.04f); b->low[i] = _mm_set1_ps(b->from[i]); b->high[i] = _mm_set1_ps(b->to[i]);
	}
}
/* 0: the triangle does not reach into the box (only if asked: box), 2: some of it is in the box and in view (only if asked: view), 1: else */
static __attribute__((noinline)) int lamp5_reaches(struct lamp5_job const *job, struct lamp5_box const *b, struct lamp5_corner const **c, boolean box, boolean view)
{
	lamp5_shape one, two, *a = &one, *o = &two; __m128 p[3], q[3]; int j, corners = 3; boolean placed = lamp5_place(job, c, a, p);

	if (!placed) view = FALSE;
	if (!box && !view) return 1;
	for (j = 0; j < 3; j++) p[j] = _mm_sub_ps(p[j], b->back[j]);
	for (j = 0; j < 3; j++)
	{
		q[j] = LAMP5_ALONG(p, b->way[j]);
		if ((_mm_movemask_ps(_mm_sub_ps(q[j], b->low[j])) & 7) == 7 || (_mm_movemask_ps(_mm_sub_ps(b->high[j], q[j])) & 7) == 7) return 0;
	}
	for (j = 0; j < 3; j++) _mm_store_ps(a->n[3 + j], q[j]);
	for (j = 0; j < 3; j++) if (!(corners = lamp5_between(&a, &o, corners, 6, 3 + j, 1.f, 3, 0.f, b->from[j], b->to[j]))) return 0;
	return view && lamp5_keep(&a, &o, corners) ? 2 : 1;
}
static __attribute__((noinline)) void lamp5_still_gather(struct lamp5_still *s, real_point3d const *centre, real radius, real_rectangle3d const *box, short plane_count, real_plane3d const *planes)
{
	long surfaces[MAXIMUM_RENDERED_SURFACES_PER_SHADOW], count;

	lamp5_gather_all = ~0ul; count = structure_visibility_build_surfaces(surfaces, MAXIMUM_RENDERED_SURFACES_PER_SHADOW, centre, radius, box, plane_count, planes, 0, NULL); lamp5_gather_all = 0;
	if (count > 0 && count < MAXIMUM_RENDERED_SURFACES_PER_SHADOW) lamp5_still_make(s, surfaces, count); else s->count = NONE;
}
/* Before a shadow's object is drawn: the visible surfaces near it, kept for structure_render_shadow. FALSE: none of them is in view and in the shadow's box. box and planes are not needed if the surfaces are known */
boolean lamp5_shadow_seen(real_point3d const *centre, real radius, real_rectangle3d const *box, short plane_count, real_plane3d const *planes)
{
	struct lamp5_job job; struct lamp5_walk walk; long count = 0, i; boolean look = lamp5_shadow_view(&job) && surface_run_count != NONE, seen = !look || !(lamp5_shade & 4); struct lamp5_still *s = lamp5_shadow_still; struct lamp5_box box5;

	if (look || vis7_now) lamp5_box_set(&box5);
	if (look)
	{
		 lamp5_begin(FALSE);
		lamp5_walk_set(&walk);
	}
	if (s && !s->count) lamp5_still_gather(s, centre, radius, box, plane_count, planes);
	if (s && s->count > 0)
	{
		unsigned long const *flags = render.environment_surface_flags; long n = s->first, last = n + s->count;

		for (; n < last; n++)
		{
			unsigned long bits = flags[lamp5_word_number[n]] & lamp5_word_bits[n], fresh;
			if (!bits) continue;
			fresh = look ? lamp5_word_new[n] & bits : 0; lamp5_word_new[n] &= ~fresh;
			for (; bits; bits &= bits - 1)
			{
				int bit = __builtin_ctzl(bits); long surface = lamp5_word_number[n] * 32 + bit; struct lamp5_corner const *c[3];

				if (fresh >> bit & 1 || !seen)
				{
					int is = lamp5_corners(&walk, surface, c) ? lamp5_reaches(&job, &box5, c, fresh >> bit & 1, !seen) : 3;
					if (!is) { lamp5_word_bits[n] &= ~(1ul << bit); continue; }
					if (is > 1) seen = TRUE;
				}
				if (count >= LAMP5_KEPT) return TRUE;		/* too many to keep: the old way */
				lamp5_kept[count++] = surface;
			}
		}
		lamp5_kept_count = count;
		return seen;
	}
	if (vis7_now) { count = vis7_list(vis7_now, &box5, lamp5_kept, LAMP5_KEPT); if (!count) return FALSE; }
	else count = structure_visibility_build_surfaces(lamp5_kept, LAMP5_KEPT, centre, radius, box, plane_count, planes, 0, NULL);
	if (count >= LAMP5_KEPT) return TRUE;
	lamp5_kept_count = count;
	for (i = 0; i < count && !seen; i++)
	{
		struct lamp5_corner const *c[3];
		seen = !lamp5_corners(&walk, lamp5_kept[i], c) || lamp5_reaches(&job, &box5, c, FALSE, TRUE) > 1;
	}
	return seen;
}
