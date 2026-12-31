/* Option shadow_boxes: the surfaces near a small shadow come from boxes that all shadows share. Included by light_triangles.h after shadow_surfaces.h; needs quick_lists.
   shadow_surfaces keeps a list for each object that is good for a hand's breadth; of those that run, jump or fall nearly all were looked for again in every picture, and with more objects than
   places in its table they pushed each other out. A box here is larger, stands square in the level and belongs to nobody: whoever's shadow lies inside uses it, so a crowd shares a few.
   Which of the surfaces reach into the shadow's own box is asked of the balls that quick_lists keeps, without those that the eye sees from behind or that are see-through: a shadow never draws on them.
   Only for shadows that the game looks for by the tree of the level (radius below .5), where it does not matter what is behind a wall. The numbers lie in the ring of shadow_surfaces. 1.2 KB more */
#ifndef SHADOW_BOX_PAD
#define SHADOW_BOX_PAD .6f
#endif
#ifndef SHADOW_BOX_WAIT
#define SHADOW_BOX_WAIT 10		/* so many pictures must a shadow stand still before it gets a list of its own */
#endif
enum { SHADOW_BOXES = 32 };
struct shadow_box { __m128 low, high; };
static struct shadow_box shadow_box_at[SHADOW_BOXES]; static struct { unsigned long first; long count; } shadow_box_list[SHADOW_BOXES];		/* count: words, 0: free, NONE: too many surfaces */
static long shadow_box_next, shadow_box_mark, shadow_box_now = NONE;

static __attribute__((noinline)) boolean shadow_box_make(long index, float const *middle, float const *most)
{
	unsigned long halves[MAXIMUM_RENDERED_SURFACES_PER_SHADOW]; real_rectangle3d box; float *b = &box.x0, reach = 0.f; long count, words, i, at; int j;

	for (j = 0; j < 3; j++) { float half = most[j] + SHADOW_BOX_PAD; b[2*j] = middle[j] - half; b[2*j + 1] = middle[j] + half; reach += half * half; }
	shadow_box_at[index].low = _mm_setr_ps(box.x0, box.y0, box.z0, 0.f); shadow_box_at[index].high = _mm_setr_ps(box.x1, box.y1, box.z1, 0.f);
	lamp_gather_all = lamp_gather_halves = ~0ul; shadow_near_gather_tree = TRUE;
	count = structure_visibility_build_surfaces((long *)halves, MAXIMUM_RENDERED_SURFACES_PER_SHADOW, (real_point3d const *)middle, square_root(reach), &box, 0, NULL, 0, NULL);
	lamp_gather_all = lamp_gather_halves = 0; shadow_near_gather_tree = FALSE;
	shadow_box_list[index].count = NONE; shadow_box_list[index].first = shadow_near_written;
	for (i = words = j = 0; i < count; i++) { words += !i || halves[i] >> 17 != halves[i - 1] >> 17; j += __builtin_popcount(halves[i] & 0xffff); }
	if (j >= MAXIMUM_RENDERED_SURFACES_PER_SHADOW || words > SHADOW_NEAR_WORDS / 4) return FALSE;
	if (shadow_near_written % SHADOW_NEAR_WORDS + words > SHADOW_NEAR_WORDS) shadow_near_written += SHADOW_NEAR_WORDS - shadow_near_written % SHADOW_NEAR_WORDS;		/* always in one piece */
	shadow_box_list[index].first = shadow_near_written; at = (long)(shadow_near_written % SHADOW_NEAR_WORDS) - 1; shadow_near_written += words; shadow_box_list[index].count = words;
	for (i = 0; i < count; i++)
	{
		if (!i || halves[i] >> 17 != halves[i - 1] >> 17) { shadow_near_number[++at] = (unsigned short)(halves[i] >> 17); shadow_near_bits[at] = 0; }
		shadow_near_bits[at] |= (halves[i] & 0xffff) << (halves[i] >> 12 & 16);
	}
	return words > 0;
}
/* a shadow begins. TRUE: shadow_box_now is a box around it */
static __attribute__((noinline)) boolean shadow_box_begin(real_matrix4x3 const *matrix, real radius, long mark)
{
	struct shadow_near_box own; float most[4]; long i, found = NONE; __m128 low, high; int j;

	shadow_box_now = NONE;
	if (!(radius > 0.f && radius * 4.f < structure_sphere_threshold)) return FALSE;
	if (shadow_box_mark != mark) { shadow_box_mark = mark; for (i = 0; i < SHADOW_BOXES; i++) shadow_box_list[i].count = 0; }
	shadow_near_box_set(&own, matrix, radius);
	for (j = 0; j < 3; j++) most[j] = (float)(fabs(own.way[0][j]) * own.half[0] + fabs(own.way[1][j]) * own.half[1] + fabs(own.way[2][j]) * own.half[2]) + .001f;
	low = _mm_setr_ps(own.middle[0] - most[0], own.middle[1] - most[1], own.middle[2] - most[2], 0.f); high = _mm_setr_ps(own.middle[0] + most[0], own.middle[1] + most[1], own.middle[2] + most[2], 0.f);
	for (i = 0; i < SHADOW_BOXES; i++)
	{
		if (!shadow_box_list[i].count || _mm_movemask_ps(_mm_min_ps(_mm_sub_ps(low, shadow_box_at[i].low), _mm_sub_ps(shadow_box_at[i].high, high)))) continue;
		if (shadow_near_written - shadow_box_list[i].first > SHADOW_NEAR_WORDS) { shadow_box_list[i].count = 0; continue; }		/* its numbers were written over */
		found = i; break;
	}
	if (found == NONE) { found = shadow_box_next; shadow_box_next = (shadow_box_next + 1) % SHADOW_BOXES; shadow_box_make(found, own.middle, most); }
	if (shadow_box_list[found].count <= 0) return FALSE;		/* too many surfaces here: as it was */
	shadow_box_now = found;
	return TRUE;
}
/* in place of the rest of lamp_shadow_of. s: the place of this object among the shadows that stand still */
static __attribute__((noinline)) boolean shadow_box_of(struct lamp_still *s, long object, real_matrix4x3 const *matrix, real radius, long mark)
{
	if (s->object == object && s->bsp_mark == mark && !memcmp(&s->radius, &radius, sizeof radius) && !memcmp(&s->matrix, matrix, sizeof *matrix))
	{
		if (s->count < NONE && ++s->count == NONE) s->count = 0;
		if (s->count >= 0) { lamp_shadow_still = s; return s->count > 0; }
	}
	else { s->object = object; s->bsp_mark = mark; s->matrix = *matrix; s->radius = radius; s->count = -1 - SHADOW_BOX_WAIT; }
	return shadow_box_begin(matrix, radius, mark) || (port_opt[O_shadow_surfaces] & 1 && shadow_near_begin(object, matrix, radius, mark));
}
/* those of a word that reach into the shadow's box */
static __attribute__((noinline)) unsigned long shadow_word_near(struct lamp_box const *q, struct light_word const *w, struct light_four const *b, unsigned long here)
{
	struct light_info const *info = (struct light_info const *)(b + w->count), *last = info + w->count; unsigned long reached = 0;
	__m128 middle_x = _mm_load1_ps(&w->x), middle_y = _mm_load1_ps(&w->y), middle_z = _mm_load1_ps(&w->z), step = _mm_load1_ps(&w->step);

	for (; info < last; b++, info++)
	{
		LIGHT_AGAIN;
		if (info->bits & here)
		{
			LIGHT_BALLS(b, x, y, z, r)
			__m128 out, p; int in;
			x = _mm_sub_ps(x, q->back[0]); y = _mm_sub_ps(y, q->back[1]); z = _mm_sub_ps(z, q->back[2]);
			#define SHADOW_WAY(i) p = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, q->way[i][0]), _mm_mul_ps(y, q->way[i][1])), _mm_mul_ps(z, q->way[i][2]))
			SHADOW_WAY(0); out = _mm_min_ps(_mm_sub_ps(p, q->low[0]), _mm_sub_ps(q->high[0], p));
			SHADOW_WAY(1); out = _mm_min_ps(out, _mm_min_ps(_mm_sub_ps(p, q->low[1]), _mm_sub_ps(q->high[1], p)));
			SHADOW_WAY(2); out = _mm_min_ps(out, _mm_min_ps(_mm_sub_ps(p, q->low[2]), _mm_sub_ps(q->high[2], p)));
			#undef SHADOW_WAY
			in = ~_mm_movemask_ps(_mm_add_ps(out, r)) & 15;
			if (in == 15) reached |= info->bits;
			else { unsigned long bits = info->bits; for (; in; in >>= 1, bits &= bits - 1) if (in & 1) reached |= bits & -bits; }
		}
	}
	return reached & here;
}
/* the visible ones that reach into the shadow's box, in order; most: too many */
static __attribute__((noinline)) long shadow_box_surfaces(struct lamp_job const *job, struct lamp_box const *box, long *list, long most)
{
	unsigned long const *flags = render.environment_surface_flags; long n = shadow_box_list[shadow_box_now].first % SHADOW_NEAR_WORDS, last = n + shadow_box_list[shadow_box_now].count, left = 0; struct lamp_walk adding; struct light_word_alone alone;
	float middle[3], half = (box->to[0] - box->from[0]) * .5f, far = square_root(half * half + box->to[1] * box->to[1] + box->to[2] * box->to[2]) * 1.0001f + .001f; int i;

	if (!light_words_ready(job->eye)) return most;
	for (i = 0; i < 3; i++) middle[i] = (&lamp_matrix->position.x)[i] + (&lamp_matrix->up.i)[i] * (box->to[0] + box->from[0]) * .5f;
	lamp_walk_set(&adding);
	while (n < last)
	{	/* some words that may have any, so that their balls come from memory while these are found; then those balls */
		struct { struct light_word const *w; struct light_four const *b; unsigned long bits; } some[16]; long count = 0, start = n, times = light_words.times;

		for (; n < last && count < 16; n++)
		{
			unsigned long word = shadow_near_number[n], bits = flags[word] & shadow_near_bits[n]; struct light_word *w; struct light_four const *b; float x, y, z, r;
			if (n + 4 < last && flags[shadow_near_number[n + 4]] & shadow_near_bits[n + 4]) light_word_ahead(shadow_near_number[n + 4]);
			if (!bits) continue;
			w = light_word_get(&adding, word, bits, &alone, &b);
			if (times != light_words.times) { times = light_words.times; lamp_walk_set(&adding); n = start - 1; count = 0; continue; }		/* all was forgotten, those found here too: once more */
			w->used |= bits; bits &= w->alive;
			if (!bits) continue;
			x = w->x - middle[0]; y = w->y - middle[1]; z = w->z - middle[2]; r = (w->reach + far) * 1.0001f;
			if (x*x + y*y + z*z > r*r) continue;
			some[count].w = w; some[count].b = b; some[count++].bits = bits;
			if (w == &alone.word) { n++; break; }		/* the next one may come to the same place */
			{ char const *p = (char const *)b, *end = p + w->count * 40; for (; p < end; p += 32) _mm_prefetch(p, _MM_HINT_T0); }
		}
		for (i = 0; i < count; i++)
		{
			unsigned long bits = shadow_word_near(box, some[i].w, some[i].b, some[i].bits), word = some[i].w->word;
			if (left + 32 > most) return most;
			for (; bits; bits &= bits - 1) list[left++] = word * 32 + __builtin_ctzl(bits);
		}
	}
	return left;
}
