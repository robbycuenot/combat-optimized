/* Option light_parts: a rectangle for each material of a moving light. Included by light_triangles.h.
   Few large surfaces hold most of the dots that these passes work out, and a light has one rectangle for all it reaches: a floor of which it lights a corner is worked out as a whole, or though the light
   ends just above it. Here the materials with large surfaces are looked at exactly after the list is made: surfaces the light does not reach leave it, and what is left of a material gets its own rectangle.
   1: the light's reach. 2: also where a highlight can be at all, for walls without a bump map and those with nearly flat ones. The picture is the same: only dots that would add nothing are left out.
   4: as 2, but by the slope that 95 of 100 dots of the bump map stay under. NOT THE SAME: single steep dots far from the highlight lose their glint */
#ifndef LAMP_PART_WORTH
#define LAMP_PART_WORTH 4000
#endif
#ifndef LAMP_PART_LEAST
#define LAMP_PART_LEAST 70000
#endif
enum { LAMP_PARTS = 48, LAMP_PART_MOST = 200, LAMP_SPOT_WORTH = 1000 };		/* materials; surfaces of one. A look costs the processor about as much as the chip needs for a hundred or two of the dots, so: how many the light can cover at most, for each surface of a material (WORTH) and at all (LEAST) */
static struct { struct surface_run const *run; short first, count; } lamp_parts[LAMP_PARTS]; static float lamp_part_rects[LAMP_PARTS * 3][4]; static long lamp_part_count, lamp_part_next, lamp_part_used; static boolean lamp_part_set;
/* What a look at a material was good for, so that those that are not worth one are left alone for the next fifteen pictures: roughly the most dots that any light saved in the picture of the last look */
#ifndef LAMP_PART_GAIN
#define LAMP_PART_GAIN 3000.f		/* for each surface */
#endif
#ifndef LAMP_PART_LOOKS
#define LAMP_PART_LOOKS 500		/* surfaces looked at in one picture at most, so that a room with many lights does not cost the processor more than the chip gets back */
#endif
static long lamp_looks, lamp_looks_scene;
enum { LAMP_GAINS = 256, LAMP_GAIN_PICTURES = 16 };
static struct { struct structure_material const *material; long scene; float gain; } lamp_gains[LAMP_GAINS]; static float lamp_part_box[4];
extern float lamp_worth(struct lamp_job const *job); extern void port_part_clip(float (*rect)[4], int count); extern int port_wall_slope(struct shader const *shader, short permutation, boolean mostly);

static float lamp_cosine(float degrees) { float x = degrees * .01745329f; x *= x; return 1.f - x * (.5f - x * (1.f / 24.f - x * (1.f / 720.f - x * (1.f / 40320.f)))); }
/* the place on the wall, from the light's foot: how far within the highlight's bounds. low, high: eye and light above the wall; (x, y) is the eye's foot */
static float lamp_spot_in(float const *eye, float over, float high, float cosine, float x, float y)
{
	float a = x - eye[0], b = y - eye[1];
	return over * high - a * x - b * y - cosine * square_root((a*a + b*b + over*over) * (x*x + y*y + high*high));
}
static float lamp_spot_edge(float const *eye, float over, float high, float cosine, float x, float y, float i, float j, float t)		/* from a place inside: the way out, never too short */
{
	float in = 0.f; int k;
	for (k = 0; k < 12 && lamp_spot_in(eye, over, high, cosine, x + i * t, y + j * t) >= 0.f; k++) { in = t; t *= 2.f; }
	for (k = 0; k < 4; k++) { float m = (in + t) * .5f; if (lamp_spot_in(eye, over, high, cosine, x + i * m, y + j * m) >= 0.f) in = m; else t = m; }
	return t;
}
/* Where the wall is flat the highlight lies around the place where a mirror would show the light. All places from which the mirrored eye and the light are seen in nearly opposite directions: every way out
   from that place leaves this shape once. It is cut out with eight sides, a tenth larger. Rows 3 and 4: the place in the wall from the light's foot */
static __attribute__((noinline)) int lamp_spot_cut(lamp_shape **a, lamp_shape **b, int corners, float const *eye, float over, float high, float cosine)
{
	static float const way[7][2] = { {1.f, 0.f}, {.8660254f, .5f}, {.5f, .8660254f}, {0.f, 1.f}, {-.5f, .8660254f}, {-.8660254f, .5f}, {-1.f, 0.f} };
	float far = square_root(eye[0]*eye[0] + eye[1]*eye[1]), i = 1.f, j = 0.f, f = high / (over + high), x = eye[0] * f, y = eye[1] * f, t = (over + high) * .5f, from, to, wide, side = 0.f, low = -.7071068f, most = .7071068f, back = -1.f, front = 1.f; int k; lamp_shape *s;

	if (far > 1e-3f) { i = eye[0] / far; j = eye[1] / far; }
	to = lamp_spot_edge(eye, over, high, cosine, x, y, i, j, t); from = lamp_spot_edge(eye, over, high, cosine, x, y, -i, -j, t);
	x += i * (to - from) * .5f; y += j * (to - from) * .5f; far = (to + from) * .5f;
	wide = lamp_spot_edge(eye, over, high, cosine, x, y, -j, i, t);
	if (!(far > 1e-4f && wide > 1e-4f)) return corners;
	for (k = 1; k < 6; k++)
	{
		float p = way[k][0], q = way[k][1], u = i * far * p - j * wide * q, v = j * far * p + i * wide * q, e = lamp_spot_edge(eye, over, high, cosine, x, y, u, v, 1.f), d = (p + q) * .7071068f * e, g = (p - q) * .7071068f * e;		/* the other half is its mirror image */
		if (q * e > side) side = q * e;
		if (g < low) low = g; if (d > most) most = d; if (p * e < back) back = p * e; if (p * e > front) front = p * e;
	}
	s = *a;
	for (k = 0; k < corners; k++) { float u = s->n[3][k] - x, v = s->n[4][k] - y; s->n[3][k] = (u * i + v * j) / far; s->n[4][k] = (v * i - u * j) / wide; }
	for (; k & 3; k++) s->n[3][k] = s->n[4][k] = 0.f;
	low *= 1.1f; most *= 1.1f; side *= 1.1f; back *= 1.1f; front *= 1.1f;		/* below 115 degrees nothing sticks out: tried with thousands of places */
	if (!(corners = lamp_between(a, b, corners, 5, 3, 1.f, 4, 0.f, back, front))) return 0;
	if (!(corners = lamp_between(a, b, corners, 5, 4, 1.f, 4, 0.f, -side, side))) return 0;
	if (!(corners = lamp_between(a, b, corners, 5, 3, .7071068f, 4, .7071068f, low, most))) return 0;
	return lamp_between(a, b, corners, 5, 3, .7071068f, 4, -.7071068f, low, most);
}
/* one triangle, as lamp_reached. FALSE: it changes no dot */
static __attribute__((noinline)) boolean lamp_part_reached(struct lamp_job const *job, struct lamp_corner const **c, float reach, float slope, boolean large, float (*own)[4], int count)
{
	lamp_shape one, two, *a = &one, *b = &two; int corners = 3, j; __m128 light = _mm_loadu_ps(job->light), p[3], q[3], normal[3], e0, e1, n, u, v; float square, root, high, r2, around, rise;

	if (!lamp_place(job, c, a, p)) return FALSE;
	lamp_part_box[0] = lamp_part_box[1] = -1.f; lamp_part_box[2] = lamp_part_box[3] = 1.f;
	if (a->n[2][0] > .004f && a->n[2][1] > .004f && a->n[2][2] > .004f)
	{	/* inside what is drawn anyway? Then it does not matter how much of it is lit */
		float const *x = a->n[0], *y = a->n[1]; float f = 1.f / a->n[2][0], g = 1.f / a->n[2][1], h = 1.f / a->n[2][2], x0 = x[0] * f, x1 = x[1] * g, x2 = x[2] * h, y0 = y[0] * f, y1 = y[1] * g, y2 = y[2] * h, *r = lamp_part_box;
		r[0] = MAX(-1.f, MIN(x0, MIN(x1, x2))); r[1] = MAX(-1.f, MIN(y0, MIN(y1, y2))); r[2] = MIN(1.f, MAX(x0, MAX(x1, x2))); r[3] = MIN(1.f, MAX(y0, MAX(y1, y2)));
		for (j = 0; j < count; j++) if (r[0] >= own[j][0] && r[1] >= own[j][1] && r[2] <= own[j][2] && r[3] <= own[j][3]) { memcpy(lamp_rect, r, sizeof lamp_rect); return TRUE; }
	}
	for (j = 0; j < 3; j++) { __m128 d = _mm_sub_ps(p[j], _mm_set1_ps(job->light[j])), h = _mm_set1_ps(reach); if ((_mm_movemask_ps(_mm_sub_ps(h, d)) & 7) == 7 || (_mm_movemask_ps(_mm_add_ps(h, d)) & 7) == 7) return FALSE; }
	for (j = 0; j < 3; j++) q[j] = _mm_sub_ps(_mm_loadu_ps(&c[j]->position.x), light);		/* the fourth number is of no use */
	e0 = _mm_sub_ps(q[1], q[0]); e1 = _mm_sub_ps(q[2], q[0]); n = lamp_cross(e1, e0); square = lamp_dot(n, n);
	if (!(square > 1e-10f)) return lamp_keep(&a, &b, corners);
	root = lamp_root(square); root *= 1.5f - .5f * square * root * root; n = _mm_mul_ps(n, _mm_set1_ps(root)); high = -lamp_dot(n, q[0]);
	if (high > reach || high < -reach) return FALSE;
	for (j = 0; j < 3; j++) normal[j] = lamp_unpack(c[j]->normal);
	if (high < 0.f)
	{
		rise = MAX(-lamp_dot(q[0], normal[0]), MAX(-lamp_dot(q[1], normal[1]), -lamp_dot(q[2], normal[2])));
		if (rise < -.01f * reach) return FALSE;		/* lit from behind. n looks out of the wall, as the corners go round the other way */
	}
	if (lamp_whole(a, 4.f * 1500.f / (854.f * 480.f))) return TRUE;		/* small: not worth a cut */
	r2 = reach * reach; large = large && high > .001f && slope < 24.f;
	if (!large && lamp_dot(q[0], q[0]) <= r2 && lamp_dot(q[1], q[1]) <= r2 && lamp_dot(q[2], q[2]) <= r2) return lamp_keep(&a, &b, corners);
	around = r2 - high * high; around = (around > 0.f ? 1.f / lamp_root(around) : 0.f) * 1.001f + .001f;
	u = _mm_mul_ps(e0, _mm_set1_ps(lamp_root(lamp_dot(e0, e0)))); v = lamp_cross(n, u);
	for (j = 0; j < 3; j++) { a->n[3][j] = lamp_dot(q[j], u); a->n[4][j] = lamp_dot(q[j], v); }
	a->n[3][3] = a->n[4][3] = 0.f;
	if (!(corners = lamp_between(&a, &b, corners, 5, 3, 1.f, 4, 0.f, -around, around))) return FALSE;
	if (!(corners = lamp_between(&a, &b, corners, 5, 4, 1.f, 4, 0.f, -around, around))) return FALSE;
	if (!(corners = lamp_between(&a, &b, corners, 5, 3, .70711f, 4, .70711f, -around, around))) return FALSE;
	if (!(corners = lamp_between(&a, &b, corners, 5, 3, .70711f, 4, -.70711f, -around, around))) return FALSE;
	if (large)
	{	/* Black is reached at 62.7 degrees; the bumps count twice. So does how far the corners' own directions are from the triangle's (smoothed walls), if they are square to each other or to it.
		   Between corners with different directions the shading mixes the ways to light and eye as well, which is off by up to a quarter of both spreads multiplied, more so close to the wall */
		float eye[2], over, turn = 1.f, apart = 0.f, size; __m128 e = _mm_loadu_ps(job->eye), t0 = lamp_unpack(c[0]->tangent), s0 = lamp_unpack(c[0]->binormal), d;
		for (j = 0; j < 3; j++)
		{
			__m128 t = lamp_unpack(c[j]->tangent), s = lamp_unpack(c[j]->binormal), m = normal[j]; float f = lamp_dot(m, n) * lamp_root(lamp_dot(m, m)), g = lamp_dot(t, s), h = lamp_dot(t, n), k = lamp_dot(s, n), x = lamp_dot(t, m), y = lamp_dot(s, m), z = lamp_dot(t, t), w = lamp_dot(s, s);
			if (f < turn) turn = f;
			if (g*g > .0009f || (h*h + k*k > .0018f && x*x + y*y > .0018f) || z < .95f || z > 1.05f || w < .95f || w > 1.05f) turn = -1.f;		/* skewed; walls without texture coordinates have none at all, and shine from every side */
			d = _mm_sub_ps(t, t0); f = lamp_dot(d, d); d = _mm_sub_ps(s, s0); g = lamp_dot(d, d); d = _mm_sub_ps(m, normal[0]); h = lamp_dot(d, d);
			apart = MAX(apart, MAX(f, MAX(g, h)));
		}
		over = high + lamp_dot(e, n);
		if (turn > .8f && apart < .3f && over > .01f)
		{
			size = lamp_dot(e0, e0); size = MAX(size, lamp_dot(e1, e1)); d = _mm_sub_ps(e1, e0); size = MAX(size, lamp_dot(d, d));
			slope = 66.f + 2.f * slope + 115.f * square_root(MAX(0.f, 2.f - 2.f * turn)) + (apart > 1e-4f ? 29.f * square_root(apart * size) * (1.f / high + 1.f / over) : 0.f);
			eye[0] = lamp_dot(e, u); eye[1] = lamp_dot(e, v);
			if (slope < 115.f && !(corners = lamp_spot_cut(&a, &b, corners, eye, over, high, lamp_cosine(slope)))) return FALSE;
		}
	}
	return lamp_keep(&a, &b, corners);
}
/* The chip has eight rectangles and draws what is inside any of them. Adds one to those of a material: to the one that grows least by it, or by itself while there is room and that saves something */
static __forceinline float lamp_part_area(float const *r) { return (r[2] - r[0] + .02f) * (r[3] - r[1] + .02f); }
static int lamp_part_add(float (*list)[4], int count, int room, float const *r)
{
	int i, best = 0; float least = 1e9f, *b;

	for (i = 0; i < count; i++)
	{
		float u[4], f; b = list[i];
		if (r[0] >= b[0] && r[1] >= b[1] && r[2] <= b[2] && r[3] <= b[3]) return count;
		u[0] = MIN(b[0], r[0]); u[1] = MIN(b[1], r[1]); u[2] = MAX(b[2], r[2]); u[3] = MAX(b[3], r[3]);
		f = lamp_part_area(u) - lamp_part_area(b); if (f < least) { least = f; best = i; }
	}
	if (count < room && (!count || least > lamp_part_area(r) + .008f)) { memcpy(list[count], r, 4 * sizeof *r); return count + 1; }
	b = list[best]; b[0] = MIN(b[0], r[0]); b[1] = MIN(b[1], r[1]); b[2] = MAX(b[2], r[2]); b[3] = MAX(b[3], r[3]);
	return count;
}
/* the list of a light has been made and is in order. Returns how many of it are left */
static __attribute__((noinline)) long lamp_parts_make(struct lamp_job const *job, long *surfaces, long count)
{
	struct surface_run const *run = surface_runs, *last = run + surface_run_count; struct lamp_walk walk; long i, k, end, left = 0; float all[4], one[4], reach = job->radius * (job->specular ? 1.21f : 1.08f) * (.985f / 1.01f), cover; int ready = lamp_ready; boolean whole = TRUE;

	lamp_part_count = lamp_part_next = lamp_part_used = 0; lamp_part_set = FALSE;
	if (surface_run_count == NONE || count <= 0 || !(port_opt[O_light_curve] & 1) || !light_curve_known()) return count;
	cover = lamp_worth(job);
	if (lamp_ready) { float w = MIN(lamp_rect[2], 1.f) - MAX(lamp_rect[0], -1.f), h = MIN(lamp_rect[3], 1.f) - MAX(lamp_rect[1], -1.f), f = w > 0.f && h > 0.f ? w * h * (.25f * PORT_OUT_W * PORT_OUT_H) : 0.f; cover = MIN(cover, f); }
	if (cover < (float)LAMP_PART_LEAST) return count;
	for (i = 1; i < count; i++) if (surfaces[i] <= surfaces[i - 1]) return count;
	memcpy(all, lamp_rect, sizeof all); one[0] = one[1] = 1e9f; one[2] = one[3] = -1e9f; lamp_walk_set(&walk);
	for (i = 0; i < count && run < last; run++)
	{
		struct lamp_corner const *c[3]; long kept = left; boolean look, full = FALSE; float *gain = NULL;

		if (surfaces[i] >= run->end_surface_index) continue;
		for (end = i + 1; end < count && surfaces[end] < run->end_surface_index; end++);
		look = end - i <= LAMP_PART_MOST && (float)((end - i) * LAMP_PART_WORTH) < cover && lamp_part_count < LAMP_PARTS && !run->transparent && lamp_corners(&walk, surfaces[i], c);
		if (look)
		{
			long slot = (((unsigned long)run->material >> 2) * 2 + (job->specular != 0)) % LAMP_GAINS, scene = render.scene_index;
			if (lamp_gains[slot].material != run->material || (unsigned long)(scene - lamp_gains[slot].scene) >= LAMP_GAIN_PICTURES) { lamp_gains[slot].material = run->material; lamp_gains[slot].scene = scene; lamp_gains[slot].gain = 0.f; }
			gain = lamp_gains[slot].scene == scene ? &lamp_gains[slot].gain : NULL;
			if (!gain && lamp_gains[slot].gain < LAMP_PART_GAIN * (end - i)) look = FALSE;
			if (lamp_looks_scene != scene) { lamp_looks_scene = scene; lamp_looks = 0; }
			if (look && lamp_looks + (end - i) > LAMP_PART_LOOKS) look = FALSE;
			if (look) lamp_looks += end - i;
		}
		if (look)
		{
			float seen = 0.f, box[4] = { 1e9f, 1e9f, -1e9f, -1e9f };
			float slope = job->specular && (port_opt[O_light_parts] & 6) ? (float)port_wall_slope(run->shader, run->material->permutation_index, (port_opt[O_light_parts] & 4) != 0) : 90.f;
			float (*own)[4] = &lamp_part_rects[lamp_part_used], u[4] = { 1e9f, 1e9f, -1e9f, -1e9f }, sum = 0.f; int n = 0, room = MIN(8, LAMP_PARTS * 3 - lamp_part_used - (LAMP_PARTS - 1 - lamp_part_count));		/* each of the others can have one at least */
			for (k = i; k < end; k++)
			{
				boolean large = FALSE;
				if (k + 6 < end) _mm_prefetch((char const *)(walk.surfaces + surfaces[k + 6]), _MM_HINT_T0);
				if (k + 3 < end) { struct lamp_corner const *d[3]; lamp_corners(&walk, surfaces[k + 3], d); _mm_prefetch((char const *)d[0], _MM_HINT_T0); _mm_prefetch((char const *)d[1], _MM_HINT_T0); _mm_prefetch((char const *)d[2], _MM_HINT_T0); }
				lamp_corners(&walk, surfaces[k], c); lamp_begin(FALSE);
				if (slope < 24.f)
				{	/* roughly how many dots */
					float x = c[1]->position.x - c[0]->position.x, y = c[1]->position.y - c[0]->position.y, z = c[1]->position.z - c[0]->position.z, u = c[2]->position.x - c[0]->position.x, v = c[2]->position.y - c[0]->position.y, w = c[2]->position.z - c[0]->position.z, most = MAX(x*x + y*y + z*z, u*u + v*v + w*w);
					float deep = job->m[2][0] * c[0]->position.x + job->m[2][1] * c[0]->position.y + job->m[2][2] * c[0]->position.z + job->m[2][3];
					large = most * job->lens * job->lens * .5f > deep * deep * (float)LAMP_SPOT_WORTH;
				}
				lamp_part_box[0] = 1e9f; look = lamp_part_reached(job, c, reach, slope, large, own, n);
				if (gain && lamp_part_box[0] < 1e9f)		/* in view */
				{
					float const *r = lamp_part_box; box[0] = MIN(box[0], r[0]); box[1] = MIN(box[1], r[1]); box[2] = MAX(box[2], r[2]); box[3] = MAX(box[3], r[3]); seen += (r[2] - r[0]) * (r[3] - r[1]) * .5f;
				}
				if (!look) continue;
				surfaces[left++] = surfaces[k]; n = lamp_part_add(own, n, room, lamp_rect);
				if (n == 1 && lamp_part_area(own[0]) * (.25f * PORT_OUT_W * PORT_OUT_H) > cover * .93f) { for (k++; k < end; k++) surfaces[left++] = surfaces[k]; full = TRUE; }		/* nothing to be had: the rest was not looked at, so all of it is drawn in the window of the light */
			}
			if (gain && seen > 0.f)
			{
				float whole_box = (box[2] - box[0]) * (box[3] - box[1]) + 1e-6f, f;
				for (k = 0, f = 0.f; k < n; k++) f += lamp_part_area(own[k]);
				seen = MIN(seen, whole_box) * MAX(0.f, 1.f - f / whole_box) * (.25f * PORT_OUT_W * PORT_OUT_H); if (seen > *gain) *gain = seen;
			}
			if (full) whole = FALSE;
			else if (left > kept)
			{
				for (k = 0; k < n; k++) { float const *r = own[k]; u[0] = MIN(u[0], r[0]); u[1] = MIN(u[1], r[1]); u[2] = MAX(u[2], r[2]); u[3] = MAX(u[3], r[3]); sum += lamp_part_area(r); }
				if (sum > lamp_part_area(u) * .92f) { memcpy(own[0], u, sizeof u); n = 1; }
				lamp_parts[lamp_part_count].run = run; lamp_parts[lamp_part_count].first = (short)lamp_part_used; lamp_parts[lamp_part_count++].count = (short)n; lamp_part_used += n;
				one[0] = MIN(one[0], u[0]); one[1] = MIN(one[1], u[1]); one[2] = MAX(one[2], u[2]); one[3] = MAX(one[3], u[3]);
			}
		}
		else { for (k = i; k < end; k++) surfaces[left++] = surfaces[k]; whole = FALSE; }
		i = end;
	}
	for (; i < count; i++) { surfaces[left++] = surfaces[i]; whole = FALSE; }
	memcpy(lamp_rect, whole && left ? one : all, sizeof all); lamp_ready = left ? (whole ? 1 : ready) : 0;
	return left;
}
/* before the triangles of a material are drawn; NULL: after the last */
static __attribute__((noinline)) void lamp_part_use(struct surface_run const *run)
{
	if (!run) { if (lamp_part_set) port_part_clip(NULL, 0); lamp_part_count = 0; lamp_part_set = FALSE; return; }
	while (lamp_part_next < lamp_part_count && lamp_parts[lamp_part_next].run < run) lamp_part_next++;
	if (lamp_part_next < lamp_part_count && lamp_parts[lamp_part_next].run == run) { port_part_clip(&lamp_part_rects[lamp_parts[lamp_part_next].first], lamp_parts[lamp_part_next].count); lamp_part_set = TRUE; }
	else if (lamp_part_set) { port_part_clip(NULL, 0); lamp_part_set = FALSE; }
}
