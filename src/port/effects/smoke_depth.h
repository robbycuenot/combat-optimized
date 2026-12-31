/* Smoke and dust that "touch" the ground softly (effect shaders whose second map is a height map, zsprites) replace the depth of every pixel. The chip needs about four
   times as long for such a pixel as for one of plain smoke. The replaced depth is never behind the sprite itself, so wherever the scene is known to lie behind the sprite
   both ways draw exactly the same pixels. This finds, in squares of 32 x 32 pixels, where that is certain - from the level's triangles and the spheres around the objects
   that are nearer than the farthest such sprite - and draws the same sprites plainly there and with the depth replaced everywhere else: two draws with window rectangles
   that share no pixel. Included by rasterizer_xbox_transparent_geometry.c; render_sprite.c records the sprites. */
#include <xmmintrin.h>
#include "port/models/slim_corners.h"
enum { SMOKE_W = 32, SMOKE_H = 24, SMOKE_SPRITES = 768, SMOKE_SURFACES = 1024, SMOKE_WORTH = 60, SMOKE_BUFFERS = 1024, SMOKE_SQUARES = 6, SMOKE_SAVED = 48 };
#ifndef SMOKE_FAR
#define SMOKE_FAR 85		/* percent */
#endif
#define SMOKE_TILE (PORT_OUT_W > SMOKE_W * 32 ? 64 : 32)		/* a row of squares has to fit into 32 bits */
#ifdef SMOKE_FORCE		/* for checks whose option list is older */
#ifdef SMOKE_FLIP		/* another answer every time */
static int smoke_flips = SMOKE_FLIP;
#define SMOKE_ON (smoke_flips++ & 1)
#else
#define SMOKE_ON 1
#endif
#else
#define SMOKE_ON PORT_TIGHT(O_smoke_depth)
#endif
/* The switch is read once, at the start of a window (build_sprite_prepare_for_window): smoke_on holds for everything recorded and drawn in it, whatever the switch does meanwhile */
struct smoke_sprite { short buffer; signed char x0, y0, x1, y1; signed char pixel; unsigned char near; float w; };	/* squares, both ends included; near: its nearest corner, in 255ths of w, the farthest; pixel: how many pixels a point of its picture covers, -1: too few for cloud_layers.h and of no interest here */
extern struct smoke_sprite smoke_sprites[SMOKE_SPRITES]; extern int smoke_count, smoke_ready, smoke_new_map, smoke_on; extern struct smoke_run { short first, last, count, squares, small; } smoke_runs[SMOKE_BUFFERS];	/* of each vertex buffer: where its sprites are among the others; squares: together, small: those of sprites with pixel -1 */
#ifdef SMOKE_DRAW
#include "structures.h"
#include "units.h"
#include "players.h"
#include "director.h"
#include "bsp3d.h"
#include "model_definitions.h"
#include "models.h"
extern long const *smoke_objects(long *count);	/* render_objects.c */
extern int port_band_on;
int smoke_said[8];		/* for looking at: groups all plain, in two parts, not at all; surfaces, objects, grids, no grid; draws of those in two parts */
static float smoke_near[SMOKE_H][SMOKE_W] __attribute__((aligned(32)));		/* 1 / depth of the nearest thing that may be in a square, 0: nothing */
static float smoke_solid[SMOKE_H][SMOKE_W] __attribute__((aligned(32)));		/* 1 / depth of the farthest point of a wall or floor that fills the square, 0: none known. Sprites behind it cannot be seen */
static float smoke_near_most[SMOKE_H], smoke_solid_most[SMOKE_H];		/* the largest number of each row */
static float smoke_reach, smoke_far; static int smoke_nx, smoke_ny, smoke_tile; static float smoke_per_tile;
/* What is looked for: things nearer than these sprites, where these sprites are. Of all sprites worth it, in cells of 4 x 4 squares: how far the farthest is, and the part of the picture they are in.
   A thing that is farther than all of them in its cells, or beside them, cannot change anything: most of the level and of the objects goes here, before it is looked at closely. */
static struct { __m128 m[4], a[3], n[4], b[3], ball[2]; float deep[SMOKE_H / 4][SMOKE_W / 4]; float mx, my, row[4]; } smoke_want __attribute__((aligned(32)));
/* m: x, y, w of a point in the picture from its place in the world, by columns; a: the same without signs. n, b: how far inside the four sides of the part with sprites; ball: how far a ball of radius 1 reaches in both; row: w alone */
static __inline __m128 smoke_abs(__m128 v) { return _mm_max_ps(v, _mm_sub_ps(_mm_setzero_ps(), v)); }
static __inline float smoke_lane(__m128 v, int i) { union { __m128 v; float f[4]; } u; u.v = v; return u.f[i]; }
/* may something nearer than the sprites be in this rectangle (-1 to 1) whose nearest point is this far? */
static int smoke_matters(float x0, float y0, float x1, float y1, float w)
{
	int cx0, cy0, cx1, cy1, x, y;
	x0 = MAX(x0, -1.f); x1 = MIN(x1, 1.f); y0 = MAX(y0, -1.f); y1 = MIN(y1, 1.f);
	if (!(x0 <= 1.f && x1 >= -1.f && y0 <= 1.f && y1 >= -1.f)) return x0 != x0 || x1 != x1 || y0 != y0 || y1 != y1;
	/* + 8.f: whole numbers are cut towards 0 */
	cx0 = (int)((x0 + 1.f) * smoke_want.mx - .03f + 8.f) - 8; cx1 = (int)((x1 + 1.f) * smoke_want.mx + .03f); cy0 = (int)((1.f - y1) * smoke_want.my - .03f + 8.f) - 8; cy1 = (int)((1.f - y0) * smoke_want.my + .03f);
	cx0 = MAX(cx0, 0); cy0 = MAX(cy0, 0); cx1 = MIN(cx1, SMOKE_W / 4 - 1); cy1 = MIN(cy1, SMOKE_H / 4 - 1);
	for (y = cy0; y <= cy1; y++) for (x = cx0; x <= cx1; x++) if (smoke_want.deep[y][x] > w) return 1;
	return 0;
}
/* a box: its middle in the picture (x, y, w) and how far it reaches from there. 0: nothing of it matters */
static __inline __attribute__((always_inline)) int smoke_box_matters(__m128 middle, __m128 reach, __m128 inside, __m128 inside_reach)
{
	float x, y, w, rx, ry, rw, n, f; union { __m128 v; float f[4]; } p, r;
	if (_mm_movemask_ps(_mm_add_ps(inside, inside_reach))) return 0;		/* all of it beyond one side */
	p.v = middle; r.v = reach; x = p.f[0]; y = p.f[1]; w = p.f[2]; rx = r.f[0]; ry = r.f[1]; rw = r.f[2] * 1.001f + .01f;
	if (w + rw < 0.f || w - rw > smoke_reach) return 0;
	if (w - rw < .1f) return 1;
	n = 1.f / (w - rw); f = 1.f / (w + rw); rx += .01f; ry += .01f;
	return smoke_matters((x - rx) * (x - rx < 0.f ? n : f), (y - ry) * (y - ry < 0.f ? n : f), (x + rx) * (x + rx > 0.f ? n : f), (y + ry) * (y + ry > 0.f ? n : f), w - rw);
}

static void smoke_mark(int x0, int y0, int x1, int y1, float q);
/* the same for a rectangle from -1 to 1, two pixels larger */
static void smoke_mark_view(float x0, float y0, float x1, float y1, float q)
{
	x0 = PIN(x0, -2.f, 2.f); x1 = PIN(x1, -2.f, 2.f); y0 = PIN(y0, -2.f, 2.f); y1 = PIN(y1, -2.f, 2.f);
	smoke_mark((int)(((x0 + 1.f) * .5f * PORT_OUT_W - 2.f) * smoke_per_tile + 64.f) - 64, (int)(((1.f - y1) * .5f * PORT_OUT_H - 2.f) * smoke_per_tile + 64.f) - 64,
		(int)(((x1 + 1.f) * .5f * PORT_OUT_W + 2.f) * smoke_per_tile + 64.f) - 64, (int)(((1.f - y0) * .5f * PORT_OUT_H + 2.f) * smoke_per_tile + 64.f) - 64, q);
}
static void smoke_mark(int x0, int y0, int x1, int y1, float q)
{
	int x, y;
	x0 = MAX(x0, 0); y0 = MAX(y0, 0); x1 = MIN(x1, smoke_nx - 1); y1 = MIN(y1, smoke_ny - 1);
	for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x++) if (smoke_near[y][x] < q) smoke_near[y][x] = q;
}
/* one triangle of the level: x, y, w of its corners. Cut off just in front of the eye; then every square, two pixels larger on each side, that lies on the inner side of all its edges */
static void smoke_triangle(float const v[3][3], int solid)
{
	float p[4][3], a, b, c, qmin = 1e9f, qmax = 0.f, top = 1e9f, bottom = -1e9f, left = 1e9f, right = -1e9f, det; int i, n = 0, x, y, x0, x1, y0, y1; float const near_w = .05f, w2 = PORT_OUT_W * .5f, h2 = PORT_OUT_H * .5f, tile = smoke_tile;

	if (v[0][2] >= near_w && v[1][2] >= near_w && v[2][2] >= near_w) { memcpy(p, v, 36); n = 3; }
	else for (i = 0; i < 3; i++)
	{
		float const *s = v[i], *e = v[i == 2 ? 0 : i + 1];
		if (s[2] >= near_w) { p[n][0] = s[0]; p[n][1] = s[1]; p[n++][2] = s[2]; }
		if ((s[2] >= near_w) != (e[2] >= near_w)) { float f = (near_w - s[2]) / (e[2] - s[2]); p[n][0] = s[0] + (e[0] - s[0]) * f; p[n][1] = s[1] + (e[1] - s[1]) * f; p[n++][2] = near_w; }
	}
	if (n < 3) return;
	for (i = 0; i < n; i++)
	{
		float q = 1.f / p[i][2]; p[i][0] = (p[i][0] * q + 1.f) * w2; p[i][1] = (1.f - p[i][1] * q) * h2; p[i][2] = q;
		qmax = MAX(qmax, q); qmin = MIN(qmin, q); top = MIN(top, p[i][1]); bottom = MAX(bottom, p[i][1]); left = MIN(left, p[i][0]); right = MAX(right, p[i][0]);
	}
	if (qmax * smoke_reach < 1.f || bottom < -2.f || top > PORT_OUT_H + 2.f || right < -2.f || left > PORT_OUT_W + 2.f) return;
	y0 = top <= 2.f ? 0 : (int)((top - 2.f) * smoke_per_tile); y1 = bottom >= PORT_OUT_H - 2.f ? smoke_ny - 1 : (int)((bottom + 2.f) * smoke_per_tile);
	x0 = left <= 2.f ? 0 : (int)((left - 2.f) * smoke_per_tile); x1 = right >= PORT_OUT_W - 2.f ? smoke_nx - 1 : (int)((right + 2.f) * smoke_per_tile);
	/* 1 / depth is a plane over the picture: a * x + b * y + c */
	{
		float ux = p[1][0] - p[0][0], uy = p[1][1] - p[0][1], uq = p[1][2] - p[0][2], tx = p[n - 1][0] - p[0][0], ty = p[n - 1][1] - p[0][1], tq = p[n - 1][2] - p[0][2], one = ux * ty, two = uy * tx;
		det = one - two;
		/* small and all about as far, or seen almost edge on: the rectangle around it, everywhere as near as its nearest corner */
		if (!(fabsf(det) > 1.f + 1e-4f * (fabsf(one) + fabsf(two))) || (x1 - x0 < 2 && y1 - y0 < 2 && qmin > qmax * .9f)) { smoke_mark(x0, y0, x1, y1, qmax); return; }
		c = 1.f / det; a = (uq * ty - uy * tq) * c; b = (ux * tq - uq * tx) * c; c = p[0][2] - a * p[0][0] - b * p[0][1];
	}
	{
		__m128 edge[4], step[4], down[4], q, q_step, q_down, most = _mm_set1_ps(qmax), much = _mm_set1_ps(1e6f), up = _mm_setr_ps(0.f, 1.f, 2.f, 3.f); float side = det > 0.f ? 1.f : -1.f, far_side = tile + 2.f, at_x, at_y;
		x0 &= ~3; at_x = x0 * tile; at_y = y0 * tile;
		for (i = 0; i < n; i++)
		{
			float const *s = p[i], *e = p[i + 1 == n ? 0 : i + 1]; float ea = (s[1] - e[1]) * side, eb = (e[0] - s[0]) * side, ec = ea * (at_x - s[0]) + eb * (at_y - s[1]);
			ec += MAX(ea * -2.f, ea * far_side) + MAX(eb * -2.f, eb * far_side) + .01f;		/* the corner of the square that is farthest inside */
			edge[i] = _mm_add_ps(_mm_set1_ps(ec), _mm_mul_ps(_mm_set1_ps(ea * tile), up)); step[i] = _mm_set1_ps(ea * tile * 4.f); down[i] = _mm_set1_ps(eb * tile);
		}
		if (n == 3) { edge[3] = _mm_set1_ps(1.f); step[3] = down[3] = _mm_setzero_ps(); }
		q = _mm_add_ps(_mm_set1_ps(c + a * at_x + b * at_y + MAX(a * -2.f, a * far_side) + MAX(b * -2.f, b * far_side)), _mm_mul_ps(_mm_set1_ps(a * tile), up)); q_step = _mm_set1_ps(a * tile * 4.f); q_down = _mm_set1_ps(b * tile);
		for (y = y0; y <= y1; y++)
		{
			__m128 e0 = edge[0], e1 = edge[1], e2 = edge[2], e3 = edge[3], k = q; float *to = smoke_near[y];
			for (x = x0; x <= x1; x += 4)
			{
				__m128 in = _mm_min_ps(_mm_min_ps(e0, e1), _mm_min_ps(e2, e3));		/* outside: negative, and nothing changes */
				_mm_store_ps(to + x, _mm_max_ps(_mm_load_ps(to + x), _mm_min_ps(_mm_min_ps(k, most), _mm_mul_ps(in, much))));
				e0 = _mm_add_ps(e0, step[0]); e1 = _mm_add_ps(e1, step[1]); e2 = _mm_add_ps(e2, step[2]); e3 = _mm_add_ps(e3, step[3]); k = _mm_add_ps(k, q_step);
			}
			for (i = 0; i < 4; i++) edge[i] = _mm_add_ps(edge[i], down[i]);
			q = _mm_add_ps(q, q_down);
		}
		if (!solid || !port_opt[O_covered_effects] || det < 0.f || right - left < tile || bottom - top < tile) return;		/* seen from behind it is not drawn */
		for (i = 0; i < n; i++)		/* once more for the squares that lie inside with all of their corners */
		{
			float const *s = p[i], *e = p[i + 1 == n ? 0 : i + 1]; float ea = (s[1] - e[1]) * side, eb = (e[0] - s[0]) * side, ec = ea * (at_x - s[0]) + eb * (at_y - s[1]);
			ec += MIN(-ea, ea * (tile + 1.f)) + MIN(-eb, eb * (tile + 1.f)) - .01f;
			edge[i] = _mm_add_ps(_mm_set1_ps(ec), _mm_mul_ps(_mm_set1_ps(ea * tile), up));
		}
		q = _mm_add_ps(_mm_set1_ps(c + a * at_x + b * at_y + MIN(-a, a * (tile + 1.f)) + MIN(-b, b * (tile + 1.f))), _mm_mul_ps(_mm_set1_ps(a * tile), up));
		for (y = y0; y <= y1; y++)
		{
			__m128 e0 = edge[0], e1 = edge[1], e2 = edge[2], e3 = edge[3], k = q; float *to = smoke_solid[y];
			for (x = x0; x <= x1; x += 4)
			{
				__m128 in = _mm_min_ps(_mm_min_ps(e0, e1), _mm_min_ps(e2, e3));
				_mm_store_ps(to + x, _mm_max_ps(_mm_load_ps(to + x), _mm_min_ps(k, _mm_mul_ps(in, much))));
				e0 = _mm_add_ps(e0, step[0]); e1 = _mm_add_ps(e1, step[1]); e2 = _mm_add_ps(e2, step[2]); e3 = _mm_add_ps(e3, step[3]); k = _mm_add_ps(k, q_step);
			}
			for (i = 0; i < n; i++) edge[i] = _mm_add_ps(edge[i], down[i]);
			q = _mm_add_ps(q, q_down);
		}
	}
}
/* bits of row y where the sprite cannot be seen; from smoke_covers */
static __inline unsigned long smoke_hidden(struct smoke_sprite const *s, int y, float w)
{
	__m128 const near_w = _mm_set1_ps(w), one = _mm_set1_ps(1.f); unsigned long bits = 0; int x;
	for (x = s->x0 >> 2; x <= s->x1 >> 2; x++) bits |= (unsigned long)_mm_movemask_ps(_mm_sub_ps(one, _mm_mul_ps(_mm_load_ps(smoke_solid[y] + x * 4), near_w))) << x * 4;
	return bits;
}
/* how near the sprite can come at most, less a little; 0 or less: it is not worth looking */
static __inline float smoke_covers(struct smoke_sprite const *s, struct transparent_geometry_group const *g)
{
	struct shader_effect const *e = (struct shader_effect const *)g->shader; float w;
	if (!port_opt[O_covered_effects] || !(s->w < 1e8f)) return 0.f;
	w = s->w * s->near * (.99f / 255.f) - .02f;
	if (e->effect.secondary_map.index != NONE) w -= fabsf((e->effect.zsprite_radius_scale != 0.f ? e->effect.zsprite_radius_scale : 1.f) * e->effect.secondary_map_radius);		/* the replaced depth */
	return w;
}
/* Large things (ships, vehicles, weapons with their generous spheres) by a box around what hangs on each of their bones. The boxes are found out from the model's corners the first
   time one is near, a few hundred corners per picture; until then the sphere counts. */
enum { SMOKE_MODELS = 48, SMOKE_BOXES = 512, SMOKE_CORNERS =
#ifdef SMOKE_AT_ONCE		/* for checking with a few pictures */
	100000
#else
	800
#endif
};
static struct smoke_model { struct model const *model; short first, count, geometry, part; long vertex; int state; } smoke_models[SMOKE_MODELS];	/* state 0: still looking, 1 known, -1 no */
static struct smoke_box { float low[3], high[3]; } smoke_boxes[SMOKE_BOXES]; static int smoke_model_count, smoke_box_count, smoke_budget;

static struct smoke_model const *smoke_model_get(struct model const *model)
{
	struct smoke_model *e = 0; int i, j;
		for (i = 0; i < smoke_model_count && smoke_models[i].model != model; i++) ;
	if (i == smoke_model_count)
	{
		if (i == SMOKE_MODELS) return 0;
		e = &smoke_models[smoke_model_count++]; memset(e, 0, sizeof *e); e->model = model; e->first = smoke_box_count; e->count = model->nodes.count;
		if (e->count <= 0 || smoke_box_count + e->count > SMOKE_BOXES) { e->state = -1; return 0; }
		for (j = 0; j < e->count; j++) for (i = 0; i < 3; i++) { smoke_boxes[e->first + j].low[i] = 1e9f; smoke_boxes[e->first + j].high[i] = -1e9f; }
		smoke_box_count += e->count;
	}
	else e = &smoke_models[i];
	while (!e->state)
	{
		struct model_geometry const *g; struct model_geometry_part const *p; unsigned long const *h; struct model_node const *nodes = (struct model_node const *)model->nodes.address; int packed, step;
		if (e->geometry >= model->geometries.count) { e->state = 1; break; }
		g = (struct model_geometry const *)model->geometries.address + e->geometry;
		if (e->part >= g->parts.count) { e->geometry++; e->part = 0; continue; }
		p = (struct model_geometry_part const *)g->parts.address + e->part; h = p->vertex_buffer.hardware_format; packed = p->vertex_buffer.type == _rasterizer_vertex_type_model_compressed; step = SLIM_SIZE(&p->vertex_buffer);
		if (!h || (!packed && p->vertex_buffer.type != _rasterizer_vertex_type_model_uncompressed)) { e->state = -1; break; }
		for (; e->vertex < p->vertex_buffer.count; e->vertex++)
		{
			byte const *v = (byte const *)(0x80000000 | h[1]) + e->vertex * (packed ? step : sizeof(struct model_vertex_uncompressed));
			_mm_prefetch((char const *)v + 160, _MM_HINT_T0); if (--smoke_budget < 0) return 0;
			for (j = 0; j < 2; j++)
			{
				int n = packed ? v[step - 4 + j] / 3 : ((struct model_vertex_uncompressed const *)v)->nodes[j]; real_point3d at; struct smoke_box *b;
				if (packed && v[step - 4 + j] >= 0xfd) n = NONE;
				if (n < 0 || n >= e->count) { if (n != NONE || !j) { e->state = -1; return 0; } continue; }
				matrix4x3_transform_point(&nodes[n].runtime_default_inverse_matrix, (real_point3d const *)v, &at); b = &smoke_boxes[e->first + n];
				for (i = 0; i < 3; i++) { float c = (&at.x)[i]; if (c < b->low[i]) b->low[i] = c; if (c > b->high[i]) b->high[i] = c; }
			}
		}
		e->vertex = 0; e->part++;
	}
	return e->state > 0 ? e : 0;
}
/* one bone's box, a little larger than it is: its sides that face the eye are what is nearest */
#ifdef SMOKE_AT_ONCE
struct smoke_dbg { long i, t; float r, x, y, w; } smoke_dbg[32]; int smoke_ndbg;
#define SMOKE_NOTE(i, t, r, x, y, w) (smoke_dbg[smoke_ndbg++ & 31] = (struct smoke_dbg){ i, t, r, x, y, w })
#else
#define SMOKE_NOTE(i, t, r, x, y, w) (void)0
#endif
static void smoke_bone(struct smoke_box const *b, real_matrix4x3 const *bone, float const m[3][4])
{
	float v[8][3], lo = 1e9f; int i, j, k, out[4] = { 0, 0, 0, 0 }; static unsigned char const side[6][4] = { {0,2,6,4}, {1,3,7,5}, {0,1,5,4}, {2,3,7,6}, {0,1,3,2}, {4,5,7,6} };
	if (b->low[0] > b->high[0]) return;
	{
		__m128 c[3], n[3], x, y, z, middle, reach, inside, inside_reach; float s = bone->scale * .5f, h[3], at[3]; real_vector3d const *a = &bone->forward;
		for (i = 0; i < 3; i++) { h[i] = (b->high[i] - b->low[i] + .06f) * s; at[i] = (b->high[i] + b->low[i]) * s; }
		for (i = 0; i < 3; i++)
		{
			x = _mm_set1_ps(a[i].i); y = _mm_set1_ps(a[i].j); z = _mm_set1_ps(a[i].k);
			c[i] = _mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.m[0], x), _mm_mul_ps(smoke_want.m[1], y)), _mm_mul_ps(smoke_want.m[2], z));
			n[i] = _mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.n[0], x), _mm_mul_ps(smoke_want.n[1], y)), _mm_mul_ps(smoke_want.n[2], z));
		}
		x = _mm_set1_ps(bone->position.x); y = _mm_set1_ps(bone->position.y); z = _mm_set1_ps(bone->position.z);
		middle = _mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.m[0], x), _mm_mul_ps(smoke_want.m[1], y)), _mm_add_ps(_mm_mul_ps(smoke_want.m[2], z), smoke_want.m[3]));
		inside = _mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.n[0], x), _mm_mul_ps(smoke_want.n[1], y)), _mm_add_ps(_mm_mul_ps(smoke_want.n[2], z), smoke_want.n[3]));
		reach = inside_reach = _mm_set1_ps(.02f);
		for (i = 0; i < 3; i++)
		{
			x = _mm_set1_ps(at[i]); y = _mm_set1_ps(h[i]);
			middle = _mm_add_ps(middle, _mm_mul_ps(c[i], x)); reach = _mm_add_ps(reach, _mm_mul_ps(smoke_abs(c[i]), y));
			inside = _mm_add_ps(inside, _mm_mul_ps(n[i], x)); inside_reach = _mm_add_ps(inside_reach, _mm_mul_ps(smoke_abs(n[i]), y));
		}
		if (!smoke_box_matters(middle, reach, inside, inside_reach)) return;
	}
	for (i = 0; i < 8; i++)
	{
		real_point3d p, w; p.x = i & 1 ? b->high[0] + .03f : b->low[0] - .03f; p.y = i & 2 ? b->high[1] + .03f : b->low[1] - .03f; p.z = i & 4 ? b->high[2] + .03f : b->low[2] - .03f;
		matrix4x3_transform_point(bone, &p, &w);
		for (j = 0; j < 3; j++) v[i][j] = w.x * m[j][0] + w.y * m[j][1] + w.z * m[j][2] + m[j][3];
		lo = MIN(lo, v[i][2]); for (k = 0; k < 4; k++) out[k] += (k & 1 ? v[i][k >> 1] : -v[i][k >> 1]) > v[i][2] * 1.02f + .02f;
	}
	if (lo > smoke_reach || out[0] == 8 || out[1] == 8 || out[2] == 8 || out[3] == 8) return;
	for (i = k = 0; i < 8; i++) k += v[i][2] < 0.f;
	if (k == 8) return;		/* behind the eye */
	if (lo < .05f)		/* partly behind the eye: what the plane just in front of it (as in smoke_triangle) cuts out of the box is as near as can be */
	{
		float x0 = 9.f, y0 = 9.f, x1 = -9.f, y1 = -9.f;
		for (i = 0; i < 8; i++) for (j = 0; j < 3; j++) if (!(i >> j & 1) && (v[i][2] >= .05f) != (v[i | 1 << j][2] >= .05f))
		{
			float const *p = v[i], *q = v[i | 1 << j]; float t = (.05f - p[2]) / (q[2] - p[2]), x = (p[0] + (q[0] - p[0]) * t) * 20.f, y = (p[1] + (q[1] - p[1]) * t) * 20.f;
			x = PIN(x, -2.f, 2.f); y = PIN(y, -2.f, 2.f); x0 = MIN(x0, x); x1 = MAX(x1, x); y0 = MIN(y0, y); y1 = MAX(y1, y);
		}
		if (x0 <= x1) SMOKE_NOTE(-1, 0, x0, x1, y0, y1), smoke_mark_view(x0, y0, x1, y1, 20.f);
	}
	else
	{
		float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, hi = 0.f;
		for (i = 0; i < 8; i++) { float q = 1.f / v[i][2], x = v[i][0] * q, y = v[i][1] * q; x0 = MIN(x0, x); x1 = MAX(x1, x); y0 = MIN(y0, y); y1 = MAX(y1, y); hi = MAX(hi, v[i][2]); }
		x0 = PIN(x0, -1.f, 1.f); x1 = PIN(x1, -1.f, 1.f); y0 = PIN(y0, -1.f, 1.f); y1 = PIN(y1, -1.f, 1.f);
		if (hi < lo + .7f || (x1 - x0) * (y1 - y0) < .05f)		/* small, like an arm: the rectangle around it will do */
		{
			smoke_mark_view(x0, y0, x1, y1, 1.f / lo);
			return;
		}
	}
	for (i = 0; i < 6; i++)
	{
		float t[3][3]; memcpy(t[0], v[side[i][0]], 12); memcpy(t[1], v[side[i][1]], 12); memcpy(t[2], v[side[i][2]], 12); smoke_triangle(t, 0); memcpy(t[1], v[side[i][3]], 12); smoke_triangle(t, 0);
	}
}
/* flags and antennas are solid; lightning, glows and beams leave no depth */
static int smoke_widgets(struct object_definition const *d)
{
	struct object_definition_widget const *w = (struct object_definition_widget const *)d->object.widgets.address; long i;
	for (i = 0; i < d->object.widgets.count; i++) if (w[i].type.group_tag == 'flag' || w[i].type.group_tag == 'ant!') return 1;
	return 0;
}
/* of an object's definition, so that far away ones cost no look at the tags */
static struct smoke_kind { long definition; float radius; int widget, model; } smoke_kinds[64];
static struct smoke_kind const *smoke_kind_get(long definition)
{
	struct smoke_kind *k = &smoke_kinds[definition & 63];
	if (k->definition != definition || !k->model)
	{
		struct object_definition const *d = object_definition_get(definition);
		k->definition = definition; k->radius = d->object.render_bounding_radius; k->widget = smoke_widgets(d); k->model = d->object.model.index != NONE ? 1 : 2;
	}
	return k;
}
static void smoke_object(long index, float const m[3][4], float sx, float sy, long skip)
{
	for (; index != NONE; )
	{
		struct object_datum *o = object_get(index); struct smoke_kind const *d = smoke_kind_get(o->definition_index); real_point3d const *p = &o->object.bounding_sphere_center; float r, x, y, w, n, f; union { __m128 v; float f[4]; } at, in;
		if (index != skip)
		{
			__m128 px = _mm_set1_ps(p->x), py = _mm_set1_ps(p->y), pz = _mm_set1_ps(p->z);
			r = MAX(o->object.bounding_sphere_radius, d->radius) * 1.25f + .1f; if (d->widget) r += 1.f;		/* flags, antennas (whether it has them now is asked below) */
			at.v = _mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.m[0], px), _mm_mul_ps(smoke_want.m[1], py)), _mm_add_ps(_mm_mul_ps(smoke_want.m[2], pz), smoke_want.m[3]));
			in.v = _mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.n[0], px), _mm_mul_ps(smoke_want.n[1], py)), _mm_add_ps(_mm_mul_ps(smoke_want.n[2], pz), smoke_want.n[3]));
			x = at.f[0]; y = at.f[1]; w = at.f[2]; smoke_said[4]++;
			/* the sphere as the box around it: the sides of the part with sprites, how far, then the cells */
			if (smoke_box_matters(at.v, _mm_mul_ps(smoke_want.ball[0], _mm_set1_ps(r)), in.v, _mm_mul_ps(smoke_want.ball[1], _mm_set1_ps(r))))
			{
				int widget = d->widget && o->object.first_widget_index != NONE;
				if (d->widget && !widget) r -= 1.f;
				n = w - r; f = 1.f / MAX(w + r, .01f);
				if (w + r > 0.f && n < smoke_reach && (widget || (!TEST_FLAG(o->object.flags, _object_invisible_bit) && d->model == 1)) &&
					fabsf(x) - w <= r * (1.f + sx) && fabsf(y) - w <= r * (1.f + sy))
				{
					struct smoke_model const *known = (r > .7f || w < 5.f) && !widget && o->object.node_matrices.offset > 0 ? smoke_model_get(model_definition_get(object_definition_get(o->definition_index)->object.model.index)) : 0;
					if (known) { real_matrix4x3 const *bones = object_get_node_matrices(index); int i; for (i = 0; i < known->count; i++) { _mm_prefetch((char const *)(bones + i + 2), _MM_HINT_T0); smoke_bone(&smoke_boxes[known->first + i], bones + i, m); } }
					else if (n < .1f) SMOKE_NOTE(index, o->object.type, r, x, y, w), smoke_mark(0, 0, SMOKE_W, SMOKE_H, 20.f);
					else
					{
						float x0 = x - r * sx, x1 = x + r * sx, y0 = y - r * sy, y1 = y + r * sy; n = 1.f / n;
						x0 *= x0 < 0.f ? n : f; x1 *= x1 > 0.f ? n : f; y0 *= y0 < 0.f ? n : f; y1 *= y1 > 0.f ? n : f;
						smoke_mark_view(x0, y0, x1, y1, n);
					}
				}
			}
			if (o->object.first_child_object_index != NONE) smoke_object(o->object.first_child_object_index, m, sx, sy, skip);
		}
		if (o->object.parent_object_index == NONE) break;		/* the next one of a thing by itself is another thing in the list */
		index = o->object.next_object_index;
	}
}
/* The surfaces come from the lists of the level's subclusters that can be seen: a box around about forty surfaces each, all of which lie wholly inside of it. Only the boxes that
   matter are opened. Which vertices a surface uses: from the materials, which are in the order of the surfaces; where each begins is kept here. */
enum { SMOKE_MATERIALS = 512 };
static struct smoke_material { long first; unsigned long vertices; } smoke_materials[SMOKE_MATERIALS + 2]; static int smoke_material_count; static struct structure_bsp const *smoke_bsp; static long smoke_bsp_mark;
static int smoke_opaque(struct structure_material const *m)		/* a wall without holes that is always there */
{
	struct shader_environment const *s;
	if (m->shader.index == NONE || m->breakable_surface_index != NONE) return 0;
	s = (struct shader_environment const *)shader_definition_get(m->shader.index);
	return ((struct shader const *)s)->base.type == _shader_type_environment && !TEST_FLAG(s->environment.flags, _shader_environment_alpha_tested_bit);
}
static int smoke_materials_get(struct structure_bsp *bsp)
{
	static long marks; long l, i; int n = 0;
	if (smoke_bsp == bsp && smoke_bsp_mark == bsp->render_unused[2]) return smoke_material_count > 0;
	smoke_bsp = bsp; if (!bsp->render_unused[2]) bsp->render_unused[2] = 0x736d6f00 + (++marks & 255); smoke_bsp_mark = bsp->render_unused[2];	/* shared with light_triangles.h, which writes a new one when it does not know this one */ smoke_material_count = 0;		/* the mark goes away when another level is loaded there */
	for (l = 0; l < bsp->lightmaps.count; l++)
	{
		struct structure_lightmap const *map = (struct structure_lightmap const *)bsp->lightmaps.address + l; struct structure_material const *material = (struct structure_material const *)map->materials.address;
		for (i = 0; i < map->materials.count; i++, material++)
		{
			if (n + 2 > SMOKE_MATERIALS || (n && material->first_surface_index < smoke_materials[n - 1].first)) return 0;
			smoke_materials[n].first = material->first_surface_index;		/* the lowest bit: vertices of 56 bytes, not 32; the next: opaque */
			if (material->vertices.type != _rasterizer_vertex_type_environment_compressed && material->vertices.type != _rasterizer_vertex_type_environment_uncompressed) return 0;
			if (!material->vertices.hardware_format) return 0;
			smoke_materials[n++].vertices = (unsigned long)material->vertices.hardware_format | (material->vertices.type != _rasterizer_vertex_type_environment_compressed) | (smoke_opaque(material) ? 2 : 0);
			smoke_materials[n].first = material->first_surface_index + material->surface_count; smoke_materials[n].vertices = 0;		/* none: not drawn. The next one takes its place if it follows at once */
			if (i + 1 < map->materials.count ? material[1].first_surface_index != smoke_materials[n].first : 1) n++;
		}
	}
	smoke_materials[n].first = 0x7fffffff; smoke_materials[n].vertices = 0; smoke_material_count = n;
	return n > 0;
}
static __inline __m128 smoke_corner(float const *p)
{
	return _mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.m[0], _mm_set1_ps(p[0])), _mm_mul_ps(smoke_want.m[1], _mm_set1_ps(p[1]))), _mm_add_ps(_mm_mul_ps(smoke_want.m[2], _mm_set1_ps(p[2])), smoke_want.m[3]));
}
static void smoke_surface(float const *const *p, int solid)
{
	__m128 v[3], low, high; float t[3][3], l[4], h[4], n, f; int i;
	{	/* how far first: most are farther than all of it */
		float const *m = smoke_want.row; float w0 = p[0][0] * m[0] + p[0][1] * m[1] + p[0][2] * m[2] + m[3], w1 = p[1][0] * m[0] + p[1][1] * m[1] + p[1][2] * m[2] + m[3], w2 = p[2][0] * m[0] + p[2][1] * m[1] + p[2][2] * m[2] + m[3], reach = smoke_reach;
		if ((w0 > reach && w1 > reach && w2 > reach) || (w0 < 0.f && w1 < 0.f && w2 < 0.f)) return;
	}
	for (i = 0; i < 3; i++) v[i] = smoke_corner(p[i]);
	low = _mm_min_ps(_mm_min_ps(v[0], v[1]), v[2]); high = _mm_max_ps(_mm_max_ps(v[0], v[1]), v[2]); _mm_storeu_ps(l, low); _mm_storeu_ps(h, high);
	if (l[2] > .1f)		/* the rectangle around it, a little too large; does it matter? */
	{
		n = 1.f / l[2]; f = 1.f / h[2];
		if (!smoke_matters(l[0] * (l[0] < 0.f ? n : f), l[1] * (l[1] < 0.f ? n : f), h[0] * (h[0] > 0.f ? n : f), h[1] * (h[1] > 0.f ? n : f), l[2] * .999f)) return;
	}
	for (i = 0; i < 3; i++) { _mm_storeu_ps(l, v[i]); t[i][0] = l[0]; t[i][1] = l[1]; t[i][2] = l[2]; }
	smoke_triangle(t, solid);
}
/* Sprites at the eye: what matters is a tiny piece of the world, but every large box that the plane through the eye cuts seems to, and there may be too many surfaces in them. How far the box is from the eye itself */
static __attribute__((noinline)) int smoke_box_far(float const *b, float reach)
{
	real_point3d const *p = &render.camera.position; float const x = MAX(MAX(b[0] - p->x, p->x - b[1]), 0.f), y = MAX(MAX(b[2] - p->y, p->y - b[3]), 0.f), z = MAX(MAX(b[4] - p->z, p->z - b[5]), 0.f);
	return x * x + y * y + z * z > reach * reach;
}
static int smoke_level(void)
{
	static unsigned short list[SMOKE_SURFACES + 16]; enum { AHEAD = 6 }; float const *corner[8][3]; int solid[8]; unsigned short const (*surfaces)[3]; long base = 0;
	struct structure_bsp *bsp = global_structure_bsp_get(); unsigned short const *flags = (unsigned short const *)render.environment_surface_flags; int c, count = 0, i, k = 0; long last[64]; short near_clusters[MAXIMUM_CLUSTERS_PER_STRUCTURE], near_count; struct render_frustum const *f = &render.frustum; float round;
	struct smoke_material const *material = smoke_materials;

	if (!smoke_materials_get(bsp) || bsp->render_unused[0] != 'pakd' || bsp->surfaces.count > 0x10000) return 0;		/* the lists as structure_visibility.c packs them: number of 16 surfaces << 16 | which of them */
	memset(last, NONE, sizeof last);
	/* what is seen and near lies in clusters that can be reached through openings as near (structure_visibility_build_surfaces relies on the same) */
	round = smoke_reach * 1.05f * sqrtf(1.f + 1.f / (f->projection_matrix[0][0] * f->projection_matrix[0][0]) + 1.f / (f->projection_matrix[1][1] * f->projection_matrix[1][1]));
	near_count = render.cluster_index == NONE ? NONE : structure_clusters_in_sphere((short)render.cluster_index, &render.camera.position, round, MAXIMUM_CLUSTERS_PER_STRUCTURE, near_clusters);
	for (c = 0; c < (near_count == NONE ? render.rendered_cluster_count : near_count); c++)
	{
		int index = near_count == NONE ? rendered_cluster_get(c)->cluster_index : near_clusters[c]; struct structure_cluster const *cluster = (struct structure_cluster const *)bsp->clusters.address + index;
		struct structure_subcluster const *s = (struct structure_subcluster const *)cluster->subclusters.address, *end = s + cluster->subclusters.count;
		if (!BIT_VECTOR_TEST_FLAG(render.visible_cluster_flags, index)) continue;
		for (; s < end; s++)
		{
			float const *b = &s->world_bounds.x0; __m128 x0, x1, xy, z, half = _mm_set1_ps(.5f), mx, my, mz, hx, hy, hz; unsigned long const *e, *stop;
			_mm_prefetch((char const *)(s + 3) + 12, _MM_HINT_T0);
			xy = _mm_loadu_ps(b); z = _mm_loadl_pi(_mm_setzero_ps(), (__m64 const *)(b + 4));		/* x0 x1 y0 y1, z0 z1 */
			x0 = _mm_shuffle_ps(xy, z, _MM_SHUFFLE(0, 0, 2, 0)); x1 = _mm_shuffle_ps(xy, z, _MM_SHUFFLE(1, 1, 3, 1));
			mx = _mm_mul_ps(_mm_add_ps(x0, x1), half); hx = _mm_mul_ps(_mm_sub_ps(x1, x0), half);
			my = _mm_shuffle_ps(mx, mx, 0x55); mz = _mm_shuffle_ps(mx, mx, 0xaa); mx = _mm_shuffle_ps(mx, mx, 0); hy = _mm_shuffle_ps(hx, hx, 0x55); hz = _mm_shuffle_ps(hx, hx, 0xaa); hx = _mm_shuffle_ps(hx, hx, 0);
			if (!smoke_box_matters(
				_mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.m[0], mx), _mm_mul_ps(smoke_want.m[1], my)), _mm_add_ps(_mm_mul_ps(smoke_want.m[2], mz), smoke_want.m[3])),
				_mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.a[0], hx), _mm_mul_ps(smoke_want.a[1], hy)), _mm_mul_ps(smoke_want.a[2], hz)),
				_mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.n[0], mx), _mm_mul_ps(smoke_want.n[1], my)), _mm_add_ps(_mm_mul_ps(smoke_want.n[2], mz), smoke_want.n[3])),
				_mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.b[0], hx), _mm_mul_ps(smoke_want.b[1], hy)), _mm_mul_ps(smoke_want.b[2], hz)))) continue;
			if (port_opt[O_smoke_at_eye] && smoke_box_far(b, round)) continue;
			smoke_said[2]++;
			for (e = (unsigned long const *)s->surface_indices.address, stop = e + *(long const *)&s->surface_indices.definition; e < stop; e++)
			{
				unsigned long group = *e >> 16, bits = *e & flags[group], known = last[group & 63];		/* a surface may be in several lists */
				if ((known >> 16) == group) bits &= ~known; else known = group << 16;
				if (!bits) continue;
				last[group & 63] = known | bits;
				_mm_prefetch((char const *)((struct structure_surface const *)bsp->surfaces.address + group * 16) + __builtin_ctzl(bits) * sizeof(struct structure_surface), _MM_HINT_T0);
				for (; bits; bits &= bits - 1) { if (count == SMOKE_SURFACES) return 0; list[count++] = (unsigned short)(group * 16 + __builtin_ctzl(bits)); }
			}
		}
	}
	smoke_said[3] += count;
	surfaces = (unsigned short const (*)[3])bsp->surfaces.address;
	/* the corners of a surface are asked for AHEAD surfaces early */
	for (i = 0; i < count + AHEAD; i++)
	{
		if (i >= AHEAD && corner[(i - AHEAD) & 7][0]) smoke_surface(corner[(i - AHEAD) & 7], solid[(i - AHEAD) & 7]);
		if (i < count)
		{
			long s = list[i]; unsigned long size, vertices;
			if (s < material[0].first || s >= material[1].first)
			{
				int low = 0, high = smoke_material_count;		/* first[low] <= s < first[high] */
				if (s < smoke_materials[0].first) { corner[i & 7][0] = 0; continue; }
				while (high - low > 1) { int middle = (low + high) / 2; if (smoke_materials[middle].first <= s) low = middle; else high = middle; }
				material = smoke_materials + low;
			}
			if (!material->vertices) { corner[i & 7][0] = 0; continue; }
			vertices = 0x80000000 | ((unsigned long const *)(material->vertices & ~3))[1]; solid[i & 7] = material->vertices & 2; size = material->vertices & 1 ? 56 : 32;
			for (k = 0; k < 3; k++) { corner[i & 7][k] = (float const *)(vertices + surfaces[s][k] * size); _mm_prefetch((char const *)corner[i & 7][k], _MM_HINT_T0); }
		}
	}
	return 1;
}
static int smoke_all;		/* how much there was the last time it was looked at closely */
static int smoke_rest, smoke_saved, smoke_tried;		/* pictures to leave out; squares of sprites that needed no depth in this picture, about */
static void smoke_look(void)
{
	float m[3][4]; static int const row[3] = { 0, 1, 3 }; struct render_frustum const *f = &render.frustum; float far_w = 0.f; long n, i, player, skip = NONE; long const *objects; int j, k, x0 = SMOKE_W, y0 = SMOKE_H, x1 = -1, y1 = -1;

	if (smoke_tried) { 
#ifdef SMOKE_AT_ONCE
		smoke_said[6] += smoke_saved; smoke_said[7] = smoke_reach * 100;
#endif
		if (smoke_saved < SMOKE_SAVED && smoke_budget >= 0) smoke_rest = 4; smoke_tried = 0; }
	smoke_saved = 0; smoke_ready = -1; smoke_tile = SMOKE_TILE; smoke_per_tile = 1.f / smoke_tile; smoke_nx = (PORT_OUT_W + smoke_tile - 1) / smoke_tile; smoke_ny = (PORT_OUT_H + smoke_tile - 1) / smoke_tile;
	if (smoke_nx > SMOKE_W || smoke_ny > SMOKE_H || f->projection_matrix[2][0] != 0.f || f->projection_matrix[2][1] != 0.f || !(f->projection_matrix[0][0] > 0.f) || !(f->projection_matrix[1][1] > 0.f) || !global_structure_bsp_get()) return;
	{	/* as far as most of what these sprites cover; and only if that is worth the time */
		int bin[24], all = 0, sum = 0;
		memset(bin, 0, sizeof bin);
		for (i = 0; i < smoke_count; i++)
		{
			struct smoke_sprite const *p = &smoke_sprites[i]; int area = (p->x1 - p->x0) * (p->y1 - p->y0);		/* one less each way: about what is covered */
			if (p->pixel < 0) continue;
			if (p->x1 > p->x0 && p->y1 > p->y0 && p->w < 24.f && smoke_runs[p->buffer].squares >= SMOKE_SQUARES) { bin[(int)p->w] += area; all += area; }
		}
		if (all < SMOKE_WORTH) return;
#ifndef SMOKE_AT_ONCE
		if (smoke_rest)		/* the last time it brought nothing: not in every picture then. But at once when much more has come: somebody fires next to the eye */
		{
			smoke_rest--;
			if (!port_opt[O_smoke_at_eye] || all < 2 * smoke_all + 500) return;
		}
		smoke_all = all;
#endif
		for (i = 0; i < 24 && sum * 100 < all * SMOKE_FAR; i++) sum += bin[i];
		for (n = 0; n < smoke_count; n++) if (smoke_sprites[n].w < i && smoke_sprites[n].pixel >= 0) far_w = MAX(far_w, smoke_sprites[n].w);
	}
	if (smoke_new_map) { smoke_new_map = 0; smoke_model_count = smoke_box_count = 0; memset(smoke_kinds, 0, sizeof smoke_kinds); }
	for (j = 0; j < 3; j++) for (i = 0; i < 4; i++)
	{
		m[j][i] = i == 3 ? f->projection_matrix[3][row[j]] : 0.f;
		for (k = 0; k < 3; k++) m[j][i] += f->projection_matrix[k][row[j]] * f->world_to_view.n[i][k];
	}
	for (k = 0; ; k++)
	{
		smoke_far = far_w; smoke_reach = far_w * 1.02f + .05f; memset(smoke_near, 0, smoke_ny * sizeof *smoke_near); memset(smoke_solid, 0, smoke_ny * sizeof *smoke_solid);
		/* where they are */
		memset(smoke_want.deep, 0, sizeof smoke_want.deep);
		for (n = 0; n < smoke_count; n++)
		{
			struct smoke_sprite const *p = &smoke_sprites[n]; int y; static int const ones[24] = { 0, 0, 0, 0, 0, 0, 0, 0, -1, -1, -1, -1, -1, -1, -1, -1 }; float const *a = (float const *)ones + 8 - (p->x0 >> 2), *b = (float const *)ones + 15 - (p->x1 >> 2); __m128 const w = _mm_set1_ps(p->w * 1.02f + .04f); typedef char eight_cells[SMOKE_W == 32 ? 1 : -1];
			if (p->pixel < 0 || !(p->w <= far_w) || smoke_runs[p->buffer].squares < SMOKE_SQUARES) continue;
			x0 = MIN(x0, p->x0); x1 = MAX(x1, p->x1); y0 = MIN(y0, p->y0); y1 = MAX(y1, p->y1);
			if (p->x1 < p->x0 || p->y1 < p->y0) continue;
			{	/* a row of cells at once: w from x0 to x1, 0 beside it */
				__m128 const left = _mm_and_ps(w, _mm_and_ps(_mm_loadu_ps(a), _mm_loadu_ps(b))), right = _mm_and_ps(w, _mm_and_ps(_mm_loadu_ps(a + 4), _mm_loadu_ps(b + 4)));
				for (y = p->y0 >> 2; y <= p->y1 >> 2; y++) { float *to = smoke_want.deep[y]; _mm_store_ps(to, _mm_max_ps(_mm_load_ps(to), left)); _mm_store_ps(to + 4, _mm_max_ps(_mm_load_ps(to + 4), right)); }
			}
		}
		if (x1 < x0) return;
		smoke_want.mx = PORT_OUT_W * .125f * smoke_per_tile; smoke_want.my = PORT_OUT_H * .125f * smoke_per_tile;
		{	/* the sides of that part, with four pixels to spare, as x - left * w and so on */
			float left = (x0 * smoke_tile - 4) * 2.f / PORT_OUT_W - 1.f, right = ((x1 + 1) * smoke_tile + 4) * 2.f / PORT_OUT_W - 1.f, top = 1.f - (y0 * smoke_tile - 4) * 2.f / PORT_OUT_H, bottom = 1.f - ((y1 + 1) * smoke_tile + 4) * 2.f / PORT_OUT_H;
			for (i = 0; i < 4; i++)
			{
				smoke_want.m[i] = _mm_setr_ps(m[0][i], m[1][i], m[2][i], 0.f);
				smoke_want.n[i] = _mm_setr_ps(m[0][i] - left * m[2][i], right * m[2][i] - m[0][i], m[1][i] - bottom * m[2][i], top * m[2][i] - m[1][i]);
			}
			memcpy(smoke_want.row, m[2], sizeof smoke_want.row);
			smoke_want.n[3] = _mm_add_ps(smoke_want.n[3], _mm_set1_ps(.02f));
			for (i = 0; i < 3; i++) smoke_want.a[i] = smoke_abs(smoke_want.m[i]);
			for (i = 0; i < 3; i++) smoke_want.b[i] = smoke_abs(smoke_want.n[i]);
			/* how far a ball reaches: the lengths of the same rows */
			smoke_want.ball[0] = _mm_sqrt_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.m[0], smoke_want.m[0]), _mm_mul_ps(smoke_want.m[1], smoke_want.m[1])), _mm_mul_ps(smoke_want.m[2], smoke_want.m[2])));
			smoke_want.ball[1] = _mm_sqrt_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(smoke_want.n[0], smoke_want.n[0]), _mm_mul_ps(smoke_want.n[1], smoke_want.n[1])), _mm_mul_ps(smoke_want.n[2], smoke_want.n[2])));
		}
		if (smoke_level()) break;
		if (k == 2) { smoke_said[6]++; return; }
		far_w *= .5f; x0 = SMOKE_W; y0 = SMOKE_H; x1 = y1 = -1;
	}
	player = local_player_get_player_index(render.local_player_index);
	if (player != NONE && director_get_perspective(render.local_player_index) == _director_perspective_first_person) skip = player_get(player)->unit_index;		/* not drawn, nor is what it carries */
	smoke_budget = SMOKE_CORNERS;
	objects = smoke_objects(&n);
	if (n >= MAXIMUM_RENDERED_OBJECTS) { smoke_said[6]++; return; }
	for (i = 0; i < n; i++)
	{	/* the next ones: flags, sphere, relatives */
		if (i + 6 < n) _mm_prefetch((char const *)&((struct object_header_datum *)object_header_data->data)[DATUM_INDEX_TO_ABSOLUTE_INDEX(objects[i + 6])].datum, _MM_HINT_T0);
		if (i + 3 < n) { struct object_datum const *o = object_get(objects[i + 3]); _mm_prefetch((char const *)o, _MM_HINT_T0); _mm_prefetch((char const *)&o->object.bounding_sphere_center, _MM_HINT_T0); _mm_prefetch((char const *)&o->object.first_child_object_index, _MM_HINT_T0); }
		smoke_object(objects[i], m, fabsf(f->projection_matrix[0][0]), fabsf(f->projection_matrix[1][1]), skip);
	}
	for (k = 0; k < smoke_ny; k++)
	{
		__m128 a = _mm_load_ps(smoke_near[k]), b = _mm_load_ps(smoke_solid[k]);
		for (j = 4; j < SMOKE_W; j += 4) { a = _mm_max_ps(a, _mm_load_ps(smoke_near[k] + j)); b = _mm_max_ps(b, _mm_load_ps(smoke_solid[k] + j)); }
		a = _mm_max_ps(a, _mm_movehl_ps(a, a)); b = _mm_max_ps(b, _mm_movehl_ps(b, b)); smoke_near_most[k] = _mm_cvtss_f32(_mm_max_ss(a, _mm_shuffle_ps(a, a, 1))); smoke_solid_most[k] = _mm_cvtss_f32(_mm_max_ss(b, _mm_shuffle_ps(b, b, 1)));
	}
	smoke_said[5]++; smoke_ready = smoke_tried = 1;
#ifdef SMOKE_AT_ONCE
	smoke_dbg[31].i = smoke_count;
#endif
}
enum { SMOKE_RECTS = 32 };
static long smoke_rect[3][SMOKE_RECTS][4]; static int smoke_rects[3];		/* [0] with the depth replaced, [1] plainly, [2] cloud_layers.h */
static void smoke_add(int kind, int x0, int y0, int x1, int y1)		/* squares, both ends included */
{
	long *r = smoke_rect[kind][smoke_rects[kind]++];
	r[0] = x0 * smoke_tile; r[1] = y0 * smoke_tile; r[2] = MIN((x1 + 1) * smoke_tile, PORT_OUT_W) - 1; r[3] = MIN((y1 + 1) * smoke_tile, PORT_OUT_H) - 1;
}
#ifndef PORT_PLAYER
__attribute__((used)) volatile short smoke_shares[1024][4];
#endif
#ifndef SPRITE_DEPTHS		/* checks set it from outside */
#define SPRITE_DEPTHS port_opt[O_sprite_depths]
#endif
static int part_make(struct transparent_geometry_group const *group, struct smoke_run const *run, unsigned long const *all, unsigned long const *open, int y0, int y1);
/* 0: as ever, 1: all of it plainly, 2: in two parts, 3: nothing of it can be seen */
static int smoke_plan(struct transparent_geometry_group const *group)
{
	struct smoke_run const *run; unsigned long plain[SMOKE_H], deep[SMOKE_H], rest = 0; int i, k, x, y, n = 0, some = 0, y0 = SMOKE_H, y1 = -1; __m128 const one = _mm_set1_ps(1.f);

	if (!smoke_on || !smoke_count || smoke_ready < 0 || !port_full_window() || port_block || port_band_on || group->triangle_buffer || group->vertex_buffers || group->dynamic_triangle_buffer_index != -4) return 0;
	if (TEST_FLAG(group->geometry_flags, _rasterizer_geometry_first_person_bit) || TEST_FLAG(group->geometry_flags, _rasterizer_geometry_no_zbuffer_bit)) return 0;
	if ((unsigned long)group->dynamic_vertex_buffer_index >= SMOKE_BUFFERS) return 0;
	run = &smoke_runs[group->dynamic_vertex_buffer_index];
	if (run->count <= 0 || run->count * 2 != group->triangle_count || run->squares < SMOKE_SQUARES || run->last >= smoke_count) return 0;		/* others in it, or too small to be worth two draws */
	if (!smoke_ready) smoke_look();
	if (smoke_ready < 0) return 0;
	/* one bit per square: under a sprite where the scene is behind, and where perhaps it is not */
	for (i = run->first; i <= run->last; i++) if (smoke_sprites[i].buffer == group->dynamic_vertex_buffer_index)
	{
		struct smoke_sprite const *s = &smoke_sprites[i]; float w = s->w * 1.01f + .02f, hide = smoke_covers(s, group); __m128 far_w = _mm_set1_ps(w); unsigned long under, all;
		n++; if (s->x1 < s->x0 || s->y1 < s->y0) continue;
		all = under = (0xffffffff >> (31 - s->x1)) & (0xffffffff << s->x0);
		if (y1 < 0) { y0 = y1 = s->y0; plain[y0] = deep[y0] = 0; }
		while (y0 > s->y0) { y0--; plain[y0] = deep[y0] = 0; }
		while (y1 < s->y1) { y1++; plain[y1] = deep[y1] = 0; }
		if (!(s->w <= smoke_far && w < smoke_reach)) { for (y = s->y0; y <= s->y1; y++) deep[y] |= hide > 0.f && smoke_solid_most[y] * hide > 1.f ? all & ~smoke_hidden(s, y, hide) : all; continue; }
		for (y = s->y0; y <= s->y1; y++)
		{
			unsigned long behind = 0;
			under = hide > 0.f && smoke_solid_most[y] * hide > 1.f ? all & ~smoke_hidden(s, y, hide) : all;
			plain[y] |= under; if (!(under & ~deep[y]) || smoke_near_most[y] * w < 1.f) continue;		/* nothing left to find out here */
			for (x = s->x0 >> 2; x <= s->x1 >> 2; x++) behind |= (unsigned long)_mm_movemask_ps(_mm_sub_ps(_mm_mul_ps(_mm_load_ps(smoke_near[y] + x * 4), far_w), one)) << x * 4;
			deep[y] |= under & ~behind;
		}
	}
	if (n * 2 != group->triangle_count || y1 < 0) return 0;
#ifndef PORT_PLAYER
	{ volatile short *t = smoke_shares[group->dynamic_vertex_buffer_index]; int j; t[0] = run->squares; t[1] = t[2] = 0; t[3] = n; for (j = y0; j <= y1; j++) { t[1] += __builtin_popcountl(plain[j] & ~deep[j]); t[2] += __builtin_popcountl(deep[j]); } }
#endif
	for (y = y0; y <= y1; y++) { plain[y] &= ~deep[y]; rest |= deep[y]; some |= plain[y] != 0; }
	if (!rest && !some) { smoke_said[0]++; smoke_saved += run->squares; return 3; }
	if (!rest) { smoke_said[0]++; smoke_saved += run->squares; return 1; }
	if (SPRITE_DEPTHS && part_make(group, run, deep, 0, y0, y1)) return 2;
	for (y = y0, k = i = 0; y <= y1 && some; y++) { unsigned long bits; for (bits = plain[y]; bits; bits &= bits - 1) k++; for (bits = deep[y]; bits; bits &= bits - 1) i++; }
	if (k < 4 && !port_opt[O_covered_effects]) return 0;
	if (k) smoke_saved += run->squares * k / (k + i);
	/* rectangles: from the first square that is left as far right, then as far down as it goes, over squares without any sprite too */
	smoke_rects[0] = smoke_rects[1] = 0;
	for (k = 0; k < 2; k++)
	{
		unsigned long const *own = k ? plain : deep, *other = k ? deep : plain; unsigned long left[SMOKE_H];
		for (y = y0; y <= y1; y++) left[y] = own[y];
		for (y = y0; y <= y1; y++) while (left[y])
		{
			unsigned long bits, end; int d = y;
			x = __builtin_ctzl(left[y]); end = ~(left[y] >> x); i = end ? MIN(__builtin_ctzl(end), 32 - x) : 32;		/* so many in a row */
			bits = (i == 32 ? 0xffffffff : (1ul << i) - 1) << x; left[y] &= ~bits;
			while (d < y1 && !((other[d + 1] | (own[d + 1] & ~left[d + 1])) & bits)) left[++d] &= ~bits;		/* nothing twice, nothing of the other kind */
			if (smoke_rects[k] == SMOKE_RECTS) return 0;
			smoke_add(k, x, y, x + i - 1, d);
		}
	}
	smoke_said[1]++; smoke_said[7] += (smoke_rects[0] + 7) / 8 + (smoke_rects[1] + 7) / 8;
	return 2;
}
static void smoke_windows(long const (*r)[4], int count, unsigned long modes)
{
	unsigned long *d = *(unsigned long **)0x192390, *p = ((unsigned long *(__stdcall *)(void *))0x188660)(d); int k;
	if (modes) { *p++ = 0x41e70; *p++ = modes; }
	*p++ = 0x2002c0; for (k = 0; k < 8; k++) *p++ = r[k < count ? k : 0][0] | r[k < count ? k : 0][2] << 16;
	*p++ = 0x2002e0; for (k = 0; k < 8; k++) *p++ = r[k < count ? k : 0][1] | r[k < count ? k : 0][3] << 16;
	*d = (unsigned long)p;
}
/* the whole picture again */
static void smoke_windows_whole(void)
{
	unsigned long *d = *(unsigned long **)0x192390, *p = ((unsigned long *(__stdcall *)(void *))0x188660)(d); int i;
	*p++ = 0x2002c0; *p++ = (PORT_OUT_W - 1) << 16; for (i = 0; i < 7; i++) *p++ = 0;
	*p++ = 0x2002e0; *p++ = (PORT_OUT_H - 1) << 16; for (i = 0; i < 7; i++) *p++ = 0;
	*d = (unsigned long)p;
}
extern int cloud_drawing;
#include "port/effects/sprite_depths.h"
/* Direct3D has the pixel program with the replaced depth: it sends that with the first draw and nothing more with the ones after */
static void smoke_draw(struct transparent_geometry_group const *group)
{
	int kind, i; unsigned long *d, *p;
	if (SPRITE_DEPTHS && part_plan.group == group) { part_draw(group); return; }
	for (kind = 0; kind < 2; kind++) for (i = 0; i < smoke_rects[kind]; i += 8)
	{
		smoke_windows(smoke_rect[kind] + i, MIN(smoke_rects[kind] - i, 8), kind && !i ? 1 : 0);
		rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
	}
	d = *(unsigned long **)0x192390; p = ((unsigned long *(__stdcall *)(void *))0x188660)(d);
	*p++ = 0x41e70; *p++ = 0x54421; *d = (unsigned long)p;
	smoke_windows_whole();
}
#endif
