/* Option quick_lists: the lists of light_lists.h in half the room and with less waiting for memory. Included by light_triangles.h.
   Where many surfaces are lit (3000 and more) the room of light_lists was too small: everything was forgotten and looked at anew in every picture, even in one that stands still.
   Here four balls take 32 bytes (they were 64): each number is counted from the middle of its word of 32 surfaces. What is lost by that is added to the size of the ball, so none is missed.
   The next words are asked for from memory while one is worked on, and a word whose surfaces are all out of the light's reach is left out at once.
   The same room is used as by light_lists, and lamp_word_at and lamp_word_want; only one of the two is in use at a time. The balls also get three quarters of the room of lamp_table */
struct light_word		/* 48 bytes, from the runs upwards */
{
	unsigned short word; unsigned char lines, count; struct light_four *room;		/* room: its lines of 32 bytes, so many; count: how many fours */
	unsigned long known, alive, shiny, used;		/* as in lamp_word */
	float until, x, y, z, reach, step;		/* a ball around all of its balls; step: what one unit of x and y stands for */
};
struct light_four { unsigned long xr[4], yz[4]; };		/* low half: x, y, whole numbers, 32768 is the middle. High half: r and z, as the upper half of a float */
struct light_info { float over; unsigned long bits; };		/* behind the fours of a word: as lamp_over; which surfaces of the word they are */
struct light_word_alone { struct light_four room[10]; struct light_word word; } __attribute__((aligned(32)));
static struct { struct light_word *words; char *end; long count, used, more, runs, mark, scene, turn, times; boolean tight; float way, eye[3]; } light_words;		/* as lamp_lists; times: how often all was forgotten; used: lines down from the end; more: lines in the room of lamp_table */
enum { LIGHT_MORE_LINES = LAMP_PLACES - LAMP_FEW_PLACES };

static __attribute__((noinline)) void light_words_forget(boolean all)
{
	long i;

	memset(lamp_word_want, 0, sizeof lamp_word_want);
	if (!all) for (i = 0; i < light_words.count; i++) lamp_word_want[light_words.words[i].word] = light_words.words[i].used;
	light_words.words = (struct light_word *)(((unsigned long)(surface_runs + light_words.runs) + 15) & ~15ul); light_words.end = (char *)((unsigned long)(render.environment_surface_indices + MAXIMUM_RENDERED_ENVIRONMENT_SURFACES) & ~31ul);
	light_words.times++; light_words.count = light_words.used = light_words.more = 0; light_words.way = 0.f; light_words.tight = !all;
}
/* the runs of a view have been made, as lamp_words_begin */
static __forceinline void light_words_begin(void) { if (surface_run_count == NONE || surface_run_count > light_words.runs) light_words.runs = 0; }
/* eye: where the picture is seen from */
static __attribute__((noinline)) boolean light_words_ready(float const *eye)
{
	long mark = lamp_level(); float x, y, z, way;

	lamp_lists.runs = 0;		/* the other way has to begin anew */
	if (surface_run_count == NONE || surface_run_count > MAXIMUM_SURFACE_RUNS / 2 || global_structure_bsp_get()->surfaces.count > LAMP_MOST_WORDS * LONG_BITS || !lamp_table_ready()) return FALSE;
	if (!light_words.runs || light_words.mark != mark || light_words.turn != (long)lamp_table_turn)
	{
		light_words.runs = surface_run_count <= LAMP_FEW_RUNS ? LAMP_FEW_RUNS : (surface_run_count + 255) & ~127; light_words.mark = mark; light_words.turn = lamp_table_turn; light_words_forget(TRUE); light_words.scene = render.scene_index; memcpy(light_words.eye, eye, sizeof light_words.eye);
	}
	x = eye[0] - light_words.eye[0]; y = eye[1] - light_words.eye[1]; z = eye[2] - light_words.eye[2]; way = x*x + y*y + z*z;
	if (way > 1e-8f)
	{
		memcpy(light_words.eye, eye, sizeof light_words.eye); light_words.way += square_root(way);
		if (way > 4.f || light_words.way > 2000.f) light_words_forget(FALSE);
	}
	if (light_words.tight && (unsigned long)(render.scene_index - light_words.scene) > 30) light_words.tight = FALSE;
	return TRUE;
}
#define LIGHT_LOW 8421376.f		/* 2 to the 23rd, and the middle of 16 bits */
static __forceinline float light_unpack(unsigned long q, float step, float middle) { union { unsigned long i; float f; } v; v.i = (q & 0xffff) | 0x4b000000; return (v.f - LIGHT_LOW) * step + middle; }
/* stores the balls of a word. ball: x y z r over. The fours and what belongs to them go to room */
static __attribute__((noinline)) void light_word_pack(struct light_word *w, float ball[5][32], unsigned long alive, long count, struct light_four *room)
{
	float low[3], high[3], half; long i, j, k, fours = (count + 3) >> 2; struct light_info *info = (struct light_info *)(room + fours); union { float f; unsigned long i; } v;

	for (j = 0; j < 3; j++) { low[j] = 1e9f; high[j] = -1e9f; }
	for (i = 0; i < count; i++) if (ball[3][i] < 1e9f) for (j = 0; j < 3; j++) { if (ball[j][i] < low[j]) low[j] = ball[j][i]; if (ball[j][i] > high[j]) high[j] = ball[j][i]; }
	if (low[0] > high[0]) low[0] = low[1] = low[2] = high[0] = high[1] = high[2] = 0.f;
	w->x = (low[0] + high[0]) * .5f; w->y = (low[1] + high[1]) * .5f; w->z = (low[2] + high[2]) * .5f; half = MAX(high[0] - low[0], high[1] - low[1]);
	w->step = half * (1.f / 65000.f) + 1e-6f; w->reach = 0.f;
	for (i = 0; i < fours * 4; i++)
	{
		long from = MIN(i, count - 1); struct light_four *four = &room[i >> 2]; float x = ball[0][from], y = ball[1][from], z = ball[2][from], r = ball[3][from], dx, dy, dz, over; unsigned long a, b;

		if (r >= 1e9f) { x = w->x; y = w->y; z = w->z; }
		a = (unsigned long)((x - w->x) / w->step + 32768.5f); b = (unsigned long)((y - w->y) / w->step + 32768.5f);
		v.f = z - w->z; v.i = (v.i + 0x8000) & 0xffff0000; b |= v.i;
		dx = light_unpack(a, w->step, w->x) - x; dy = light_unpack(b, w->step, w->y) - y; dz = v.f + w->z - z;
		v.f = (r + (float)(fabs(dx) + fabs(dy) + fabs(dz))) * 1.0001f + .0001f; v.i = (v.i + 0xffff) & 0xffff0000; four->xr[i & 3] = a | v.i; four->yz[i & 3] = b;
		if (r >= 1e9f) w->reach = 1e15f; else { x -= w->x; y -= w->y; z -= w->z; over = square_root(x*x + y*y + z*z) * 1.0001f + v.f; if (over > w->reach) w->reach = over; }
	}
	for (k = 0; k < fours; k++)
	{
		float over = ball[4][4 * k]; unsigned long bits = 0;
		for (j = 0; j < 4 && alive; j++, alive &= alive - 1) { bits |= alive & -alive; if (ball[4][4 * k + j] < over) over = ball[4][4 * k + j]; }
		info[k].over = over; info[k].bits = bits;
	}
}
/* looks at these surfaces of a word, as lamp_word_make */
static __attribute__((noinline)) struct light_word *light_word_make(struct lamp_walk *walk, long word, unsigned long asked, struct light_word *old, struct light_word_alone *alone)
{
	struct light_word *w = old; unsigned long bits, alive = 0, shiny = 0; float ball[5][32] __attribute__((aligned(16))), until = 1.f; long count = 0, i, n = 0, lines; struct light_four *room;
	__m128 eye = _mm_setr_ps(light_words.eye[0], light_words.eye[1], light_words.eye[2], 0.f); struct surface_run const *run = NULL; boolean drawn = TRUE, bright = TRUE; struct { struct lamp_corner const *c[3]; long bit; } from[32];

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
			ball[4][count] = size * .999f + light_words.way - .001f;
			low = _mm_min_ps(p0, _mm_min_ps(p1, p2)); high = _mm_max_ps(p0, _mm_max_ps(p1, p2)); middle = _mm_mul_ps(_mm_add_ps(low, high), _mm_set1_ps(.5f)); _mm_storeu_ps(f, middle);
			p0 = _mm_sub_ps(p0, middle); p1 = _mm_sub_ps(p1, middle); p2 = _mm_sub_ps(p2, middle); most = lamp_dot(p0, p0); size = lamp_dot(p1, p1); most = MAX(most, size); size = lamp_dot(p2, p2); most = MAX(most, size);
			ball[0][count] = f[0]; ball[1][count] = f[1]; ball[2][count] = f[2]; ball[3][count] = (most > 0.f ? most * lamp_root(most) : 0.f) * 1.001f + .0005f;
		}
		else { ball[0][count] = ball[1][count] = ball[2][count] = ball[4][count] = 0.f; ball[3][count] = 1e15f; }
		alive |= 1ul << from[i].bit; count++;
	}
	n = (count + 3) >> 2; lines = n + ((n + 3) >> 2);
	if (!w || w->lines < lines)
	{	/* a new place. If there is none: all over again, but only once in a picture */
		#define LIGHT_FULL(extra) ((char *)(light_words.words + light_words.count + (extra)) > light_words.end - (light_words.used + (light_words.more + lines > LIGHT_MORE_LINES ? lines : 0)) * 32)
		if (LIGHT_FULL(1) && light_words.scene != render.scene_index) { light_words.scene = render.scene_index; if (w) asked |= w->used; light_words_forget(FALSE); w = NULL; for (i = 0; i < count; i++) ball[4][i] = -1e9f; until = -1.f; }
		if (LIGHT_FULL(!w)) { w = &alone->word; w->word = (unsigned short)word; w->used = 0; w->room = room = alone->room; }
		else
		{
			if (!w) { lamp_word_at[word] = (unsigned short)light_words.count; w = &light_words.words[light_words.count++]; w->word = (unsigned short)word; w->used = 0; }
			if (light_words.more + lines > LIGHT_MORE_LINES) { light_words.used += lines; room = (struct light_four *)(light_words.end - light_words.used * 32); }
			else { room = (struct light_four *)(lamp_table.surface + LAMP_FEW_PLACES + light_words.more); light_words.more += lines; }
			w->room = room; w->lines = (unsigned char)lines;
		}
		#undef LIGHT_FULL
	}
	else room = w->room;
	w->known = asked; w->alive = alive; w->shiny = shiny; w->until = light_words.way + until; w->count = (unsigned char)n;
	if (count) light_word_pack(w, ball, alive, count, room); else w->reach = 0.f;
	return w;
}
/* the word and its balls: what is not known of it yet is looked at */
static __forceinline struct light_word *light_word_get(struct lamp_walk *walk, long word, unsigned long asked, struct light_word_alone *alone, struct light_four const **room)
{
	long slot = lamp_word_at[word]; struct light_word *w = NULL;

	if (slot < light_words.count && light_words.words[slot].word == word) w = &light_words.words[slot];
	if (!w || (asked & ~w->known) || light_words.way > w->until) w = light_word_make(walk, word, asked, w, alone);
	*room = w->room;
	return w;
}
/* asks memory for a word that comes soon, and for the balls of one that comes sooner */
static __forceinline void light_word_ahead(long word)
{
	long slot = lamp_word_at[word]; if (slot < light_words.count) { char const *p = (char const *)&light_words.words[slot]; _mm_prefetch(p, _MM_HINT_T0); _mm_prefetch(p + 32, _MM_HINT_T0); }
}
static __forceinline void light_balls_ahead(long word)
{
	long slot = lamp_word_at[word], lines;
	if (slot < light_words.count && light_words.words[slot].word == word) { char const *p = (char const *)light_words.words[slot].room; for (lines = light_words.words[slot].count; lines >= 0; lines--, p += 32) _mm_prefetch(p, _MM_HINT_T0); }
}
#define LIGHT_AGAIN __asm__ volatile("" ::: "memory")		/* what stands in memory is read where it is needed; the compiler would copy all of it to another place first, for every word */
static unsigned long const light_low_bits[4] __attribute__((aligned(16))) = { 0xffff, 0xffff, 0xffff, 0xffff }, light_high_bits[4] __attribute__((aligned(16))) = { 0xffff0000, 0xffff0000, 0xffff0000, 0xffff0000 }, light_whole[4] __attribute__((aligned(16))) = { 0x4b000000, 0x4b000000, 0x4b000000, 0x4b000000 };
static float const light_low[4] __attribute__((aligned(16))) = { LIGHT_LOW, LIGHT_LOW, LIGHT_LOW, LIGHT_LOW };
#define LIGHT_BALLS(b, x, y, z, r) \
	__m128 x = _mm_load_ps((float const *)(b)->xr), y = _mm_load_ps((float const *)(b)->yz), r = _mm_and_ps(x, *(__m128 const *)light_high_bits), z = _mm_add_ps(_mm_and_ps(y, *(__m128 const *)light_high_bits), middle_z); \
	x = _mm_add_ps(_mm_mul_ps(_mm_sub_ps(_mm_or_ps(_mm_and_ps(x, *(__m128 const *)light_low_bits), *(__m128 const *)light_whole), *(__m128 const *)light_low), step), middle_x); \
	y = _mm_add_ps(_mm_mul_ps(_mm_sub_ps(_mm_or_ps(_mm_and_ps(y, *(__m128 const *)light_low_bits), *(__m128 const *)light_whole), *(__m128 const *)light_low), step), middle_y);
struct light_ask		/* all that is asked about a light */
{
	__m128 back[3], away, way, scale, reach1, step1, step2, step3, much1, much2, much3, most, depth[4], many; struct lamp_edges edges; struct lamp_sides sides; struct lamp_ray ray; struct lamp_walk walk; float at[3], far, box[4], rect[4]; struct lamp_job const *job; long looks; boolean exact;
};
/* which of these triangles does the light reach? They make its rectangle larger */
static __attribute__((noinline)) int light_exact(struct light_ask *q, long first, unsigned long bits, unsigned long here, int out, __m128 reach)
{
	struct { struct lamp_corner const *c[3]; int k; boolean flat; } some[4]; float r[4]; int k, i, n = 0, gone = 0;

	_mm_storeu_ps(r, reach);
	for (k = 0; k < 4 && bits; k++, bits &= bits - 1) if ((out >> k & 1) && (bits & -bits & here))
	{
		if (--q->looks < 0 || !lamp_corners(&q->walk, first + __builtin_ctzl(bits), some[n].c)) { q->exact = FALSE; break; }		/* then the light's rectangle is the one around its box */
		for (i = 0; i < 3; i++) _mm_prefetch((char const *)some[n].c[i], _MM_HINT_T0);
		some[n].k = k; some[n++].flat = q->walk.flat;
	}
	for (i = 0; i < n; i++)
	{
		struct lamp_walk walk; walk.flat = some[i].flat;
		if (!lamp_reached(&q->ray, &walk, some[i].c, r[some[i].k])) gone |= 1 << some[i].k;
	}
	if (memcmp(q->rect, lamp_rect, sizeof lamp_rect)) { memcpy(q->rect, lamp_rect, sizeof lamp_rect); lamp_sides_set(q->job, &q->sides, q->box); }
	return gone;
}
/* those of a word that the light reaches */
static __attribute__((noinline)) unsigned long light_word_lit(struct light_ask *q, struct light_word const *w, struct light_four const *b, unsigned long here)
{
	struct light_info const *info = (struct light_info const *)(b + w->count), *last = info + w->count; unsigned long reached = 0; long first = w->word * LONG_BITS;
	__m128 middle_x = _mm_load1_ps(&w->x), middle_y = _mm_load1_ps(&w->y), middle_z = _mm_load1_ps(&w->z), step = _mm_load1_ps(&w->step);

	for (; info < last; b++, info++)
	{
		LIGHT_AGAIN;
		if (info->bits & here)
		{
			LIGHT_BALLS(b, x, y, z, r)
			__m128 dx = _mm_sub_ps(x, q->back[0]), dy = _mm_sub_ps(y, q->back[1]), dz = _mm_sub_ps(z, q->back[2]), square = _mm_add_ps(_mm_add_ps(_mm_mul_ps(dx, dx), _mm_mul_ps(dy, dy)), _mm_mul_ps(dz, dz)), m = _mm_add_ps(q->most, r), s, reach; int in;

			if (_mm_movemask_ps(_mm_sub_ps(_mm_mul_ps(m, m), square)) == 15) continue;
			s = _mm_mul_ps(_mm_min_ps(_mm_sub_ps(_mm_load1_ps(&info->over), q->way), q->away), q->scale); reach = q->reach1;
			#define LAMP_STEP(at, much) reach = _mm_add_ps(reach, _mm_min_ps(much, _mm_max_ps(_mm_sub_ps(at, s), _mm_setzero_ps())))
			LAMP_STEP(q->step1, q->much1); LAMP_STEP(q->step2, q->much2); LAMP_STEP(q->step3, q->much3);
			#undef LAMP_STEP
			m = _mm_add_ps(reach, r); in = ~_mm_movemask_ps(_mm_sub_ps(_mm_mul_ps(m, m), square)) & 15;
			if (!in) continue;
			{ struct lamp_four four; four.c[0] = x; four.c[1] = y; four.c[2] = z; four.r = r; in &= ~_mm_movemask_ps(lamp_beyond(&q->edges, &four)); }
			if (!in) continue;
			if (q->exact)
			{
				__m128 least = _mm_setzero_ps(), deep, in_ball; int out;
				#define LAMP_SIDE(i) least = _mm_min_ps(least, _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(q->sides.n[i][0], x), _mm_mul_ps(q->sides.n[i][1], y)), _mm_add_ps(_mm_mul_ps(q->sides.n[i][2], z), q->sides.d[i])), _mm_mul_ps(q->sides.size[i], r)));
				LAMP_SIDE(0) LAMP_SIDE(1) LAMP_SIDE(2) LAMP_SIDE(3) LAMP_SIDE(4)
				#undef LAMP_SIDE
				/* and those that cover many points and lie partly outside the light's ball: perhaps it does not reach the triangle at all */
				deep = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, q->depth[0]), _mm_mul_ps(y, q->depth[1])), _mm_add_ps(_mm_mul_ps(z, q->depth[2]), q->depth[3])); in_ball = _mm_sub_ps(reach, r); in_ball = _mm_mul_ps(in_ball, _mm_max_ps(in_ball, _mm_setzero_ps()));
				out = (_mm_movemask_ps(least) | _mm_movemask_ps(_mm_max_ps(_mm_sub_ps(_mm_mul_ps(deep, deep), _mm_mul_ps(_mm_mul_ps(r, r), q->many)), _mm_sub_ps(in_ball, square)))) & in;
				if (out && !(in &= ~light_exact(q, first, info->bits, here, out, reach))) continue;
			}
			if (in == 15) reached |= info->bits;
			else { unsigned long bits = info->bits; for (; in; in >>= 1, bits &= bits - 1) if (in & 1) reached |= bits & -bits; }
		}
	}
	return reached & here;
}
/* halves: as for lamp_lit_words. The same list, or a few surfaces more, because the balls are a little larger */
static __attribute__((noinline)) long light_lit_words(struct lamp_job const *job, long *surfaces, long halves, long most)
{
	boolean specular = job->specular, rough; struct light_ask q; struct lamp_walk adding; struct light_word_alone alone; long left = 0, i;
	unsigned long const *half = (unsigned long const *)surfaces + most - halves, *last_half = (unsigned long const *)surfaces + most;

	lamp_ready = 0;
	if (halves <= 0) return halves;
	rough = specular && light_words.tight;		/* no room to know more */
	memmove(surfaces + most - halves, surfaces, halves * sizeof(long));
	q.job = job; lamp_walk_set(&q.walk); lamp_walk_set(&adding); lamp_edges_set(job, &q.edges);
	for (i = 0; i < 3; i++) { q.at[i] = job->light[i]; q.back[i] = q.ray.back[i] = _mm_set1_ps(job->light[i]); }
	q.away = _mm_set1_ps(job->away); q.way = _mm_set1_ps(light_words.way);
	{	/* the reach of the light, as in lamp_lit_list */
		float one = 1000.f * job->radius;
		q.scale = _mm_set1_ps(job->radius * job->lens * one / (16.f * job->away * job->away));
		q.reach1 = _mm_set1_ps((specular ? 1.21f : 1.08f) * job->radius); q.much1 = _mm_set1_ps(specular ? 0.f : .13f * job->radius); q.much2 = _mm_set1_ps(.23f * job->radius); q.much3 = _mm_set1_ps(.51f * job->radius);
		q.step1 = _mm_set1_ps(one * 1.001f); q.step2 = _mm_set1_ps(one * .501f); q.step3 = _mm_set1_ps(one * .251f);
		q.far = 1.951f * job->radius; q.most = _mm_set1_ps(q.far);
	}
	for (i = 0; i < 4; i++) q.depth[i] = _mm_set1_ps(job->m[2][i]); q.many = _mm_set1_ps(3.1416f * job->lens * job->lens / LAMP_MANY);
	q.exact = !specular;
	if (q.exact) { q.looks = (long)(lamp_worth(job) * (1.f / LAMP_EXACT)); lamp_begin(FALSE); q.ray.light = _mm_loadu_ps(job->light); q.ray.job = job; lamp_box_rect(job, q.box); lamp_sides_set(job, &q.sides, q.box); memcpy(q.rect, lamp_rect, sizeof q.rect); }
	while (half < last_half)
	{
		long word = *half >> 17; unsigned long asked = (*half & 0xffff) << (*half >> 12 & 16), reached = 0; struct light_word *w; struct light_four const *b;

		if (++half < last_half && *half >> 17 == word) asked |= *half++ << 16;
		if (half + 7 < last_half) light_word_ahead(half[7] >> 17);
		if (half + 3 < last_half) light_balls_ahead(half[3] >> 17);
		if (rough)		/* what is not known yet is just drawn */
		{
			long slot = lamp_word_at[word];
			if (slot >= light_words.count || light_words.words[slot].word != word || light_words.way > light_words.words[slot].until) { reached = asked; goto list; }
			w = &light_words.words[slot]; b = w->room; reached = asked & ~w->known;
		}
		else { w = light_word_get(&adding, word, asked, &alone, &b); q.way = _mm_set1_ps(light_words.way); }
		if (!reached) w->used |= asked;
		asked &= specular ? w->shiny & w->alive : w->alive;
		if (asked)
		{
			float x = w->x - q.at[0], y = w->y - q.at[1], z = w->z - q.at[2], r = (w->reach + q.far) * 1.0001f;
			if (x*x + y*y + z*z <= r*r) reached |= light_word_lit(&q, w, b, asked);
		}
	list:
		for (; reached; reached &= reached - 1) surfaces[left++] = word * LONG_BITS + __builtin_ctzl(reached);
	}
	if (!q.exact) { lamp_rect[0] = lamp_rect[1] = -1.f; lamp_rect[2] = lamp_rect[3] = 1.f; }		/* the box around the light is enough: port_box_clip need not cut the triangles */
	lamp_ready = left != 0;		/* never slices: only some of the triangles were cut, so their shape is not known */
	return left;
}
