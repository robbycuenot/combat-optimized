/* Option light_lists: lists for moving lights that cost the processor little. Included by light_triangles.h.
   With many lights the same few thousand surfaces were asked about again and again, more of them than the table of 2048 places holds, so that most were worked out anew for each light and each pass.
   Here a surface is looked at once and then known for many pictures, in words of 32 surfaces as they come from structure_visibility.c: which of them are turned to the eye and drawn by these passes at all,
   and of those the balls around them, four side by side. A word is looked at again when the eye has moved so far that one of the others could have turned to it.
   All this lies behind the runs of render.environment_surface_indices, where nothing else is kept, so it needs no memory (only the tables below, 16 KB).
   1: light, 2: highlights (listed only roughly; exact lists for them cost much and saved the chip nothing) */
struct lamp_word { unsigned short word, balls, room, pad; unsigned long known, alive, shiny, used; float until; };		/* balls: number of its last four, counted from the end of the room; room: how many fours; used: asked for since all was forgotten; until: good until the eye has come so far */
struct lamp_balls { __m128 x, y, z, r; };
struct lamp_word_alone { struct lamp_balls balls[8]; float over[9]; struct lamp_word word; };
enum { LAMP_MOST_WORDS = 2048, LAMP_FEW_RUNS = 256, LAMP_MOST_BALLS = (MAXIMUM_RENDERED_ENVIRONMENT_SURFACES * 4 - LAMP_FEW_RUNS * 32) / 64 };
static float lamp_over[LAMP_MOST_BALLS + 1];		/* for each four: how far the eye is in front of the lowest of them at least, plus the way it had come by then */
static unsigned short lamp_word_at[LAMP_MOST_WORDS]; static unsigned long lamp_word_want[LAMP_MOST_WORDS];		/* want: asked for in the time before, so it is looked at together */
static struct { struct lamp_word *words; struct lamp_balls *end; long count, used, runs, mark, scene; boolean tight; float way, eye[3]; } lamp_lists;		/* words from the runs upwards, balls from the end down; used: fours; way: that the eye has come */
extern float lamp_worth(struct lamp_job const *job); extern unsigned long lamp_gather_halves;		/* structure_visibility.c: ~0 gives 16 surfaces as one number, group << 16 | bits */

#if !LAMP_OFFCHECK
static boolean lamp_run_shines(struct surface_run const *run) { return run->shader->base.type == _shader_type_environment && shader_environment_get(run->shader)->environment.specular.brightness > 0.f; }		/* others get no highlights: rasterizer_environment_specular_light_draw */
#endif
static void lamp_words_forget(boolean all)
{
	long i;

	memset(lamp_word_want, 0, sizeof lamp_word_want);
	if (!all) for (i = 0; i < lamp_lists.count; i++) lamp_word_want[lamp_lists.words[i].word] = lamp_lists.words[i].used;
	lamp_lists.words = (struct lamp_word *)(surface_runs + lamp_lists.runs); lamp_lists.end = (struct lamp_balls *)((unsigned long)(render.environment_surface_indices + MAXIMUM_RENDERED_ENVIRONMENT_SURFACES) & ~15ul);
	lamp_lists.count = lamp_lists.used = 0; lamp_lists.way = 0.f; lamp_lists.tight = !all;
}
static void light_words_begin(void);
static void lamp_words_begin(void)		/* the runs of a view have been made. Did they need more room than was left to them? */
{
	light_words_begin();
	if (surface_run_count == NONE) lamp_lists.runs = 0;		/* everything was written over */
	else if (surface_run_count > lamp_lists.runs && lamp_lists.runs) lamp_lists.runs = 0;
}
static __attribute__((noinline)) boolean lamp_words_ready(struct lamp_job const *job)
{
	long mark = lamp_level(); float eye[3], x, y, z, way; int i;

	if (surface_run_count == NONE || surface_run_count > MAXIMUM_SURFACE_RUNS / 2 || global_structure_bsp_get()->surfaces.count > LAMP_MOST_WORDS * LONG_BITS) return FALSE;
	for (i = 0; i < 3; i++) eye[i] = job->eye[i] + job->light[i];
	if (!lamp_lists.runs || lamp_lists.mark != mark)
	{
		lamp_lists.runs = surface_run_count <= LAMP_FEW_RUNS ? LAMP_FEW_RUNS : (surface_run_count + 255) & ~127; lamp_lists.mark = mark; lamp_words_forget(TRUE); lamp_lists.scene = render.scene_index; memcpy(lamp_lists.eye, eye, sizeof eye);
	}
	x = eye[0] - lamp_lists.eye[0]; y = eye[1] - lamp_lists.eye[1]; z = eye[2] - lamp_lists.eye[2]; way = x*x + y*y + z*z;
	if (way > 1e-8f)
	{
		memcpy(lamp_lists.eye, eye, sizeof eye); lamp_lists.way += square_root(way);
		if (way > 4.f || lamp_lists.way > 2000.f) lamp_words_forget(FALSE);
	}
	if (lamp_lists.tight && (unsigned long)(render.scene_index - lamp_lists.scene) > 30) lamp_lists.tight = FALSE;
	return TRUE;
}
/* looks at these surfaces of a word. old: its place if it has one. alone: used if there is no room */
static __attribute__((noinline)) struct lamp_word *lamp_word_make(struct lamp_walk *walk, long word, unsigned long asked, struct lamp_word *old, struct lamp_word_alone *alone)
{
	struct lamp_word *w = old; unsigned long bits, alive = 0, shiny = 0; float ball[5][32] __attribute__((aligned(16))), until = 1.f; long count = 0, i, k, n = 0; struct lamp_balls *b;
	__m128 eye = _mm_setr_ps(lamp_lists.eye[0], lamp_lists.eye[1], lamp_lists.eye[2], 0.f); struct surface_run const *run = NULL; float *over; boolean drawn = TRUE, bright = TRUE; struct { struct lamp_corner const *c[3]; long bit; } from[32];

	asked = (asked | lamp_word_want[word] | (old ? old->used : 0)) & render.environment_surface_flags[word];
	{ char const *s = (char const *)(walk->surfaces + word * LONG_BITS + __builtin_ctzl(asked)), *last = (char const *)(walk->surfaces + word * LONG_BITS + 32 - __builtin_clzl(asked)); for (; s < last; s += 32) _mm_prefetch(s, _MM_HINT_T0); }
	for (bits = asked; bits; bits &= bits - 1)		/* all their corners first, so that they come while the first ones are worked out */
	{
		long bit = __builtin_ctzl(bits), surface = word * LONG_BITS + bit;

		from[n].bit = bit;
		if (!lamp_corners(walk, surface, from[n].c)) { from[n++].c[0] = NULL; shiny |= 1ul << bit; until = -1.f; continue; }		/* not known: near everything, and asked again in the next picture */
		if (walk->run != run) { run = walk->run; drawn = !run->transparent; bright = lamp_run_shines(run); }
		if (!drawn) continue;
		if (bright) shiny |= 1ul << bit;
		_mm_prefetch((char const *)from[n].c[0], _MM_HINT_T0); _mm_prefetch((char const *)from[n].c[1], _MM_HINT_T0); _mm_prefetch((char const *)from[n].c[2], _MM_HINT_T0); n++;
	}
	for (i = 0; i < n; i++)
	{
		struct lamp_corner const *const *c = from[i].c; __m128 p0, p1, p2, low, high, middle, normal; float f[4], size, most;

		if (c[0])
		{
			p0 = _mm_loadu_ps(&c[0]->position.x); p1 = _mm_loadu_ps(&c[1]->position.x); p2 = _mm_loadu_ps(&c[2]->position.x);		/* the fourth number is of no use */
			normal = lamp_cross(_mm_sub_ps(p1, p0), _mm_sub_ps(p2, p0)); size = lamp_dot(normal, normal); size = size > 1e-10f ? lamp_root(size) : 0.f;
			size *= lamp_dot(normal, _mm_sub_ps(p0, eye));		/* good to 1 in 3000 */
			if (size < -.001f) { size = size * -.999f - .0009f; if (size < until) until = size; continue; }		/* seen from behind: not drawn */
			ball[4][count] = size * .999f + lamp_lists.way - .001f;
			low = _mm_min_ps(p0, _mm_min_ps(p1, p2)); high = _mm_max_ps(p0, _mm_max_ps(p1, p2)); middle = _mm_mul_ps(_mm_add_ps(low, high), _mm_set1_ps(.5f)); _mm_storeu_ps(f, middle);
			p0 = _mm_sub_ps(p0, middle); p1 = _mm_sub_ps(p1, middle); p2 = _mm_sub_ps(p2, middle); most = lamp_dot(p0, p0); size = lamp_dot(p1, p1); most = MAX(most, size); size = lamp_dot(p2, p2); most = MAX(most, size);
			ball[0][count] = f[0]; ball[1][count] = f[1]; ball[2][count] = f[2]; ball[3][count] = (most > 0.f ? most * lamp_root(most) : 0.f) * 1.001f + .0005f;
		}
		else { ball[0][count] = ball[1][count] = ball[2][count] = ball[4][count] = 0.f; ball[3][count] = 1e15f; }
		alive |= 1ul << from[i].bit; count++;
	}
	k = (count + 3) >> 2;
	if (!w || w->room < k)
	{	/* a new place. If there is none: all over again, but only once in a picture */
		if ((char *)(lamp_lists.words + lamp_lists.count + 1) > (char *)(lamp_lists.end - lamp_lists.used - k) && lamp_lists.scene != render.scene_index) { lamp_lists.scene = render.scene_index; if (w) asked |= w->used; lamp_words_forget(FALSE); w = NULL; for (i = 0; i < count; i++) ball[4][i] = -1e9f; until = -1.f; }
		if ((char *)(lamp_lists.words + lamp_lists.count + !w) > (char *)(lamp_lists.end - lamp_lists.used - k)) { w = &alone->word; w->used = 0; b = alone->balls; over = alone->over; }
		else
		{
			if (!w) { lamp_word_at[word] = lamp_lists.count; w = &lamp_lists.words[lamp_lists.count++]; w->word = word; w->used = 0; }
			lamp_lists.used += k; w->balls = lamp_lists.used; w->room = k; b = lamp_lists.end - lamp_lists.used; over = &lamp_over[w->balls - k + 1];
		}
	}
	else { b = lamp_lists.end - w->balls; over = &lamp_over[w->balls - w->room + 1]; }
	while (count & 3) { for (i = 0; i < 5; i++) ball[i][count] = count ? ball[i][count - 1] : 0.f; count++; }
	for (i = k = 0; i < count; i += 4, k++) { b[k].x = _mm_load_ps(&ball[0][i]); b[k].y = _mm_load_ps(&ball[1][i]); b[k].z = _mm_load_ps(&ball[2][i]); b[k].r = _mm_load_ps(&ball[3][i]); over[k] = MIN(MIN(ball[4][i], ball[4][i + 1]), MIN(ball[4][i + 2], ball[4][i + 3])); }
	w->known = asked; w->alive = alive; w->shiny = shiny; w->until = lamp_lists.way + until;
	return w;
}
/* the triangle itself: does the light reach it, and where in the picture? FALSE: it changes no pixel */
struct lamp_ray { __m128 back[3], light; struct lamp_job const *job; };
static __forceinline boolean lamp_reached(struct lamp_ray const *ray, struct lamp_walk const *walk, struct lamp_corner const **c, float reach)
{
	struct lamp_job const *job = ray->job; int corners = 3, j; lamp_shape one, two, *a = &one, *b = &two; float rise[3], around, high, square, r2; __m128 p0, p1, p2, e0, e1, n, u, v, p[3]; boolean steep = FALSE;

	if (!lamp_place(job, c, a, p)) return FALSE;
	for (j = 0; j < 3; j++) { __m128 q = _mm_sub_ps(p[j], ray->back[j]); __m128 h = _mm_set1_ps(reach); if ((_mm_movemask_ps(_mm_sub_ps(h, q)) & 7) == 7 || (_mm_movemask_ps(_mm_add_ps(h, q)) & 7) == 7) return FALSE; }		/* beside the ball */
	p0 = _mm_sub_ps(_mm_loadu_ps(&c[0]->position.x), ray->light); p1 = _mm_sub_ps(_mm_loadu_ps(&c[1]->position.x), ray->light); p2 = _mm_sub_ps(_mm_loadu_ps(&c[2]->position.x), ray->light);		/* the fourth number is of no use */
	e0 = _mm_sub_ps(p1, p0); e1 = _mm_sub_ps(p2, p0); n = lamp_cross(e0, e1); square = lamp_dot(n, n); high = 0.f;
	if (square > 1e-10f)
	{
		float root = lamp_root(square); root *= 1.5f - .5f * square * root * root; n = _mm_mul_ps(n, _mm_set1_ps(root)); high = -lamp_dot(n, p0);
		if (high > reach || high < -reach) return FALSE;
	}
	if (high < 0.f || (walk->flat && job->faint > 0.f))
	{
		__m128 normal[3]; float best; boolean faint = walk->flat && job->faint > 0.f;
		normal[0] = lamp_unpack(c[0]->normal); normal[1] = lamp_unpack(c[1]->normal); normal[2] = lamp_unpack(c[2]->normal);
		rise[0] = -lamp_dot(p0, normal[0]); rise[1] = -lamp_dot(p1, normal[1]); rise[2] = -lamp_dot(p2, normal[2]);
		best = MAX(rise[0], MAX(rise[1], rise[2]));
		if (best <= 0.f && (faint || best < -.01f * reach)) return FALSE;		/* lit from behind */
		if (faint && best < job->faint * reach && lamp_dot(normal[0], normal[1]) > .95f && lamp_dot(normal[0], normal[2]) > .95f && lamp_dot(normal[1], normal[2]) > .95f)		/* else the way through the triangle is not what it seems */
		{
			__m128 t0 = lamp_unpack(c[0]->tangent), t1 = lamp_unpack(c[1]->tangent), t2 = lamp_unpack(c[2]->tangent);
			if (lamp_dot(t0, t1) > .95f && lamp_dot(t0, t2) > .95f && lamp_dot(t1, t2) > .95f)
			{ steep = TRUE; reach = best / job->faint; if (high >= reach || high <= -reach) return FALSE; }
		}
	}
	if (!steep && lamp_whole(a, LAMP_SMALL)) return TRUE;
	if (!(square > 1e-10f)) return lamp_keep(&a, &b, corners);
	r2 = reach * reach;
	if (!steep && lamp_dot(p0, p0) <= r2 && lamp_dot(p1, p1) <= r2 && lamp_dot(p2, p2) <= r2) return lamp_keep(&a, &b, corners);
	/* in the triangle's plane the ball is a disc around the point below the light: rows 3 and 4 are the place in the plane from there */
	around = r2 - high * high; around = (around > 0.f ? 1.f / lamp_root(around) : 0.f) * 1.001f + .001f;
	u = _mm_mul_ps(e0, _mm_set1_ps(lamp_root(lamp_dot(e0, e0)))); v = lamp_cross(n, u);
	a->n[3][0] = lamp_dot(p0, u); a->n[3][1] = lamp_dot(p1, u); a->n[3][2] = lamp_dot(p2, u); a->n[3][3] = 0.f;
	a->n[4][0] = lamp_dot(p0, v); a->n[4][1] = lamp_dot(p1, v); a->n[4][2] = lamp_dot(p2, v); a->n[4][3] = 0.f;
	if (steep) { a->n[5][0] = rise[0] + 1e-4f; a->n[5][1] = rise[1] + 1e-4f; a->n[5][2] = rise[2] + 1e-4f; a->n[5][3] = 0.f; }
	/* row 5: as in lamp_lit_list */
	#define LAMP_WAY(i, X, j, Y) if (!(corners = lamp_between(&a, &b, corners, 5 + steep, i, X, j, Y, -around, around))) return FALSE; if (steep && !(corners = lamp_within(&a, &b, corners, 6, i, job->faint * (X), j, job->faint * (Y), 5, 1.f))) return FALSE;
	LAMP_WAY(3, 1.f, 4, 0.f) LAMP_WAY(4, 1.f, 4, 0.f) LAMP_WAY(3, .70711f, 4, .70711f) LAMP_WAY(3, .70711f, 4, -.70711f)
	#undef LAMP_WAY
	return lamp_keep(&a, &b, corners);
}
/* the part of the picture that the box around the light covers: port_box_clip draws nothing beyond it */
static void lamp_box_rect(struct lamp_job const *job, float *box)
{
	int i, j; float r = job->radius * 1.13f;

	box[0] = box[1] = 1.f; box[2] = box[3] = -1.f;
	for (i = 0; i < 8; i++)
	{
		float v[3];
		for (j = 0; j < 3; j++) v[j] = job->m[j][0] * (job->light[0] + (i & 1 ? r : -r)) + job->m[j][1] * (job->light[1] + (i & 2 ? r : -r)) + job->m[j][2] * (job->light[2] + (i & 4 ? r : -r)) + job->m[j][3];
		if (v[2] < .02f) { box[0] = box[1] = -1.f; box[2] = box[3] = 1.f; return; }
		for (j = 0; j < 2; j++) { float f = v[j] / v[2]; if (f < box[j]) box[j] = MAX(f, -1.f); if (f > box[j + 2]) box[j + 2] = MIN(f, 1.f); }
	}
}
/* The rectangle found so far, as planes. A ball inside all of them cannot make it larger. A side that has reached the box around the light needs none */
struct lamp_sides { __m128 n[5][3], d[5], size[5]; };
static __attribute__((noinline)) void lamp_sides_set(struct lamp_job const *job, struct lamp_sides *s, float const *box)
{
	int i, j;

	for (i = 0; i < 5; i++)
	{
		float p[4], sign = i & 2 ? -1.f : 1.f, side = i < 4 ? lamp_rect[i] : 0.f, size;
		if (i == 4) for (j = 0; j < 4; j++) p[j] = job->m[2][j] - (j == 3 ? .004f : 0.f);		/* in front of the eye */
		else if (i < 2 ? side <= box[i] : side >= box[i]) p[0] = p[1] = p[2] = p[3] = 0.f;
		else for (j = 0; j < 4; j++) p[j] = sign * (job->m[i & 1][j] - side * job->m[2][j]);
		size = p[0]*p[0] + p[1]*p[1] + p[2]*p[2]; size = size > 0.f ? size * lamp_root(size) * 1.001f : 0.f;
		for (j = 0; j < 3; j++) s->n[i][j] = _mm_set1_ps(p[j]); s->d[i] = _mm_set1_ps(p[3]); s->size[i] = _mm_set1_ps(size);
	}
}
#ifndef LAMP_MANY
#define LAMP_MANY 16000.f		/* a surface whose ball covers more points is looked at exactly */
#endif
#ifndef LAMP_EXACT
#define LAMP_EXACT 60.f		/* so many points of the picture must a light cover for each surface that is looked at exactly */
#endif
/* halves: what lies near the light as structure_visibility.c gives it, 16 surfaces in a number. They are moved to the end of surfaces, which has room for most numbers: each stands for one surface at least, so none is written over before it is read */
static __attribute__((noinline)) long lamp_lit_words(struct lamp_job const *job, long *surfaces, long halves, long most)
{
	boolean specular = job->specular; struct lamp_ray ray; struct lamp_walk walk, adding; struct lamp_sides sides; struct lamp_edges edges; struct lamp_word_alone alone; long left = 0, i, looks = 0; boolean exact = !specular, rough; __m128 back[3], depth[4], many, away, way, scale, reach1, step1, step2, step3, much1, much2, much3; float box[4], rect[4];
	unsigned long const *half = (unsigned long const *)surfaces + most - halves, *last_half = (unsigned long const *)surfaces + most;

	lamp_ready = 0;
	if (halves <= 0) return halves;
	rough = specular && lamp_lists.tight;		/* no room to know more */
	memmove(surfaces + most - halves, surfaces, halves * sizeof(long));
	lamp_walk_set(&walk); lamp_walk_set(&adding); lamp_edges_set(job, &edges);
	for (i = 0; i < 3; i++) back[i] = ray.back[i] = _mm_set1_ps(job->light[i]);
	away = _mm_set1_ps(job->away); way = _mm_set1_ps(lamp_lists.way);
	{	/* the reach of the light, as in lamp_lit_list */
		float one = 1000.f * job->radius;
		scale = _mm_set1_ps(job->radius * job->lens * one / (16.f * job->away * job->away));
		reach1 = _mm_set1_ps((specular ? 1.21f : 1.08f) * job->radius); much1 = _mm_set1_ps(specular ? 0.f : .13f * job->radius); much2 = _mm_set1_ps(.23f * job->radius); much3 = _mm_set1_ps(.51f * job->radius);
		step1 = _mm_set1_ps(one * 1.001f); step2 = _mm_set1_ps(one * .501f); step3 = _mm_set1_ps(one * .251f);
	}
	for (i = 0; i < 4; i++) depth[i] = _mm_set1_ps(job->m[2][i]); many = _mm_set1_ps(3.1416f * job->lens * job->lens / LAMP_MANY);
	if (exact) { looks = (long)(lamp_worth(job) * (1.f / LAMP_EXACT)); lamp_begin(FALSE); ray.light = _mm_loadu_ps(job->light); ray.job = job; lamp_box_rect(job, box); lamp_sides_set(job, &sides, box); memcpy(rect, lamp_rect, sizeof rect); }
	while (half < last_half)
	{
		long word = *half >> 17, k, slot; unsigned long asked = (*half & 0xffff) << (*half >> 12 & 16), reached = 0, here, alive; struct lamp_word *w = NULL; struct lamp_balls const *b; float const *over;

		if (++half < last_half && *half >> 17 == word) asked |= *half++ << 16;
		slot = lamp_word_at[word];
		if (slot < lamp_lists.count && lamp_lists.words[slot].word == word) w = &lamp_lists.words[slot];
		if (rough)		/* what is not known yet is just drawn */
		{
			if (!w || lamp_lists.way > w->until) { reached = asked; goto list; }
			reached = asked & ~w->known;
		}
		else if (!w || (asked & ~w->known) || lamp_lists.way > w->until) { w = lamp_word_make(&adding, word, asked, w, &alone); way = _mm_set1_ps(lamp_lists.way); }
		alive = w->alive; if (!reached) w->used |= asked;
		if (w == &alone.word) { b = alone.balls; over = alone.over; } else { b = lamp_lists.end - w->balls; over = &lamp_over[w->balls - w->room + 1]; }
		here = asked & (specular ? w->shiny & alive : alive);
		if (!here) goto list;
		for (; alive; b++, over++)
		{
			__m128 s, reach = reach1, x, y, z, m, square; int in; unsigned long bit[4], some = 0;
			for (k = 0; k < 4; k++, alive &= alive - 1) { bit[k] = alive & -alive & here; some |= bit[k]; }
			if (!some) continue;
			s = _mm_mul_ps(_mm_min_ps(_mm_sub_ps(_mm_load1_ps(over), way), away), scale);
			#define LAMP_STEP(at, much) reach = _mm_add_ps(reach, _mm_min_ps(much, _mm_max_ps(_mm_sub_ps(at, s), _mm_setzero_ps())))
			LAMP_STEP(step1, much1); LAMP_STEP(step2, much2); LAMP_STEP(step3, much3);
			#undef LAMP_STEP
			x = _mm_sub_ps(b->x, back[0]); y = _mm_sub_ps(b->y, back[1]); z = _mm_sub_ps(b->z, back[2]); m = _mm_add_ps(reach, b->r);
			square = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)); in = ~_mm_movemask_ps(_mm_sub_ps(_mm_mul_ps(m, m), square)) & 15;
			if (!in) continue;
			{ struct lamp_four four; four.c[0] = b->x; four.c[1] = b->y; four.c[2] = b->z; four.r = b->r; in &= ~_mm_movemask_ps(lamp_beyond(&edges, &four)); }
			if (!in) continue;
			if (exact)
			{
				__m128 least = _mm_setzero_ps(); int out; float r[4];
				#define LAMP_SIDE(i) least = _mm_min_ps(least, _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(sides.n[i][0], b->x), _mm_mul_ps(sides.n[i][1], b->y)), _mm_add_ps(_mm_mul_ps(sides.n[i][2], b->z), sides.d[i])), _mm_mul_ps(sides.size[i], b->r)));
				LAMP_SIDE(0) LAMP_SIDE(1) LAMP_SIDE(2) LAMP_SIDE(3) LAMP_SIDE(4)
				#undef LAMP_SIDE
				out = _mm_movemask_ps(least) & in;
				{	/* and those that cover many points and lie partly outside the light's ball: perhaps it does not reach the triangle at all */
					__m128 deep = _mm_add_ps(_mm_add_ps(_mm_mul_ps(b->x, depth[0]), _mm_mul_ps(b->y, depth[1])), _mm_add_ps(_mm_mul_ps(b->z, depth[2]), depth[3])), in_ball = _mm_sub_ps(reach, b->r);
					in_ball = _mm_mul_ps(in_ball, _mm_max_ps(in_ball, _mm_setzero_ps()));
					out |= _mm_movemask_ps(_mm_max_ps(_mm_sub_ps(_mm_mul_ps(deep, deep), _mm_mul_ps(_mm_mul_ps(b->r, b->r), many)), _mm_sub_ps(in_ball, square))) & in;
				}
				if (out)
				{
					_mm_storeu_ps(r, reach);
					for (k = 0; k < 4; k++) if ((out >> k & 1) && bit[k])
					{
						struct lamp_corner const *c[3];
						if (--looks < 0 || !lamp_corners(&walk, word * LONG_BITS + __builtin_ctzl(bit[k]), c)) { exact = FALSE; break; }		/* then the light's rectangle is the one around its box */
						if (!lamp_reached(&ray, &walk, c, r[k])) in &= ~(1 << k);
					}
					if (memcmp(rect, lamp_rect, sizeof rect)) { memcpy(rect, lamp_rect, sizeof rect); lamp_sides_set(job, &sides, box); }
				}
			}
			for (k = 0; k < 4; k++) if (in >> k & 1) reached |= bit[k];
		}
	list:
		for (; reached; reached &= reached - 1) surfaces[left++] = word * LONG_BITS + __builtin_ctzl(reached);
	}
	if (!exact) { lamp_rect[0] = lamp_rect[1] = -1.f; lamp_rect[2] = lamp_rect[3] = 1.f; }		/* the box around the light is enough: port_box_clip need not cut the triangles */
	lamp_ready = left != 0;		/* never slices: only some of the triangles were cut, so their shape is not known */
	return left;
}
#include "port/world/quick_lists.h"
#if !LAMP_OFFCHECK
/* the list for a light, in place of structure_visibility_build_surfaces and lamp_lit_list. FALSE: this light is left to them */
static __attribute__((noinline)) boolean light_words_list(struct lamp_job const *job, long *surfaces, long *count, real_point3d const *centre, real radius, short cluster_count, short const *clusters)
{
	float eye[3]; long halves; int i;

	for (i = 0; i < 3; i++) eye[i] = job->eye[i] + job->light[i];
	if (!light_words_ready(eye)) return FALSE;
	lamp_gather_halves = ~0ul; halves = structure_visibility_build_surfaces(surfaces, MAXIMUM_RENDERED_SURFACES_PER_POINT_LIGHT, centre, radius, NULL, 0, NULL, cluster_count, clusters); lamp_gather_halves = 0;
	*count = light_lit_words(job, surfaces, halves, MAXIMUM_RENDERED_SURFACES_PER_POINT_LIGHT);
	return TRUE;
}
static __attribute__((noinline)) boolean lamp_words_list(long light, boolean specular, long *surfaces, long *count, real_point3d const *centre, real radius, short cluster_count, short const *clusters)
{
	struct lamp_job job; long halves;

	if (!(port_opt[O_light_lists] & (specular ? 2 : 1)) || port_light_marking || !lamp_light_job(light, specular, 0, &job)) return FALSE;
	if (port_opt[O_quick_lists]) return light_words_list(&job, surfaces, count, centre, radius, cluster_count, clusters);
	light_words.runs = 0;
	if (!lamp_words_ready(&job)) return FALSE;
	lamp_gather_halves = ~0ul; halves = structure_visibility_build_surfaces(surfaces, MAXIMUM_RENDERED_SURFACES_PER_POINT_LIGHT, centre, radius, NULL, 0, NULL, cluster_count, clusters); lamp_gather_halves = 0;
	*count = lamp_lit_words(&job, surfaces, halves, MAXIMUM_RENDERED_SURFACES_PER_POINT_LIGHT);
	if (port_opt[O_light_parts] & 1) *count = lamp_parts_make(&job, surfaces, *count);
	return TRUE;
}
#endif
