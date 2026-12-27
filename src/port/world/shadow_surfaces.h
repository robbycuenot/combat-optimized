/* shadow_surfaces: less processor time for shadows, lights and what is seen. Option shadow_surfaces is a sum of
   1 this file: the surfaces of the level near a shadow that moves are kept from picture to picture
   2 structure_visibility.c, gather_clusters: whole words of surfaces are marked, and only counted when there could be too many
   4 structure_visibility.c, structure_visibility_find_objects: is a ball in view, four planes at a time
   0 is as it was */
/* the surfaces of the level near a shadow that moves. Included by lamp_list.h.
   Looking for them (structure_visibility_build_surfaces) cost more than anything else that is done for a shadow, and in every picture, for an object that moves a hand's breadth.
   So they are looked for once in a larger box, visible or not, and kept as words of 32 bits like those of the shadows that stand still, for as long as the shadow's box is inside the larger one.
   From the visible ones of them the balls that lamp_table keeps say which reach into the shadow's own box; the others could not get any shadow (outside there is no picture and no light left, see
   rasterizer_environment_shadow_draw). That leaves fewer than the game would draw.
   The game looks either by the tree of the level (small shadows) or only in the clusters that a ball reaches through open portals; in the second case the clusters are asked for in every picture,
   and the list is only good for the same ones: so nothing behind a wall gets a shadow that it did not get. 12 KB. */
#ifndef SHADOW_NEAR_PAD
#define SHADOW_NEAR_PAD .3f
#endif
#ifndef SHADOW_NEAR_WORDS
#define SHADOW_NEAR_WORDS 1280
#endif
enum { SHADOW_NEAR_NEAR = 32, SHADOW_NEAR_CLUSTERS = 7 };
struct shadow_near_box { float way[3][3], middle[3], half[3]; };
static struct shadow_near_near { long object, mark; struct shadow_near_box box; unsigned long first; short count /* words; NONE: too many */, used, rest, cluster_count /* NONE: by the tree */, clusters[SHADOW_NEAR_CLUSTERS]; } shadow_near_near[SHADOW_NEAR_NEAR];
static unsigned long shadow_near_bits[SHADOW_NEAR_WORDS], shadow_near_written = SHADOW_NEAR_WORDS; static unsigned short shadow_near_number[SHADOW_NEAR_WORDS]; static struct shadow_near_near *shadow_near_now;
extern unsigned long lamp_gather_all; extern int shadow_near_gather_tree; extern real structure_sphere_threshold;

static void shadow_near_box_set(struct shadow_near_box *b, real_matrix4x3 const *matrix, real radius)
{
	int i;
	memcpy(b->way[0], &matrix->up, 12); memcpy(b->way[1], &matrix->forward, 12); memcpy(b->way[2], &matrix->left, 12);
	for (i = 0; i < 3; i++) b->middle[i] = (&matrix->position.x)[i] + b->way[0][i] * (1.765f * radius);
	b->half[0] = 2.275f * radius; b->half[1] = b->half[2] = 1.01f * radius;		/* as lamp_box_set */
}
static boolean shadow_near_inside(struct shadow_near_box const *in, struct shadow_near_box const *out)
{
	float x = in->middle[0] - out->middle[0], y = in->middle[1] - out->middle[1], z = in->middle[2] - out->middle[2]; int i, j;
	for (i = 0; i < 3; i++)
	{
		float const *a = out->way[i]; float reach = (float)fabs(a[0]*x + a[1]*y + a[2]*z) + .001f;
		for (j = 0; j < 3; j++) reach += (float)fabs(a[0]*in->way[j][0] + a[1]*in->way[j][1] + a[2]*in->way[j][2]) * in->half[j];
		if (!(reach <= out->half[i])) return FALSE;
	}
	return TRUE;
}
static __attribute__((noinline)) void shadow_near_make(struct shadow_near_near *s)
{
	long surfaces[MAXIMUM_RENDERED_SURFACES_PER_SHADOW], count, i, words; real_plane3d planes[6]; real_rectangle3d box; real_point3d middle; float *b = &box.x0, reach = 0.f; int j;

	for (i = 0; i < 3; i++)
	{
		float const *a = s->box.way[i]; float d = a[0]*s->box.middle[0] + a[1]*s->box.middle[1] + a[2]*s->box.middle[2], most;
		for (j = 0; j < 3; j++) { (&planes[2*i].n.i)[j] = a[j]; (&planes[2*i + 1].n.i)[j] = -a[j]; }
		planes[2*i].d = d - s->box.half[i]; planes[2*i + 1].d = -d - s->box.half[i]; reach += s->box.half[i] * s->box.half[i];
		most = (float)(fabs(s->box.way[0][i]) * s->box.half[0] + fabs(s->box.way[1][i]) * s->box.half[1] + fabs(s->box.way[2][i]) * s->box.half[2]);
		(&middle.x)[i] = s->box.middle[i]; b[2*i] = s->box.middle[i] - most; b[2*i + 1] = s->box.middle[i] + most;
	}
	reach = square_root(reach); if (s->cluster_count >= 0) reach = MAX(reach, structure_sphere_threshold);
	lamp_gather_all = ~0ul; shadow_near_gather_tree = s->cluster_count < 0;
	count = structure_visibility_build_surfaces(surfaces, MAXIMUM_RENDERED_SURFACES_PER_SHADOW, &middle, reach, &box, 6, planes, MAX(s->cluster_count, 0), s->cluster_count < 0 ? NULL : s->clusters);
	lamp_gather_all = 0; shadow_near_gather_tree = FALSE;
	s->count = NONE; if (count >= MAXIMUM_RENDERED_SURFACES_PER_SHADOW) return;
	for (i = words = 0; i < count; i++) words += !i || surfaces[i] >> 5 != surfaces[i - 1] >> 5;
	if (words > SHADOW_NEAR_WORDS / 4) return;
	if (shadow_near_written % SHADOW_NEAR_WORDS + words > SHADOW_NEAR_WORDS) shadow_near_written += SHADOW_NEAR_WORDS - shadow_near_written % SHADOW_NEAR_WORDS;		/* always in one piece */
	s->first = shadow_near_written; shadow_near_written += words; s->count = words; j = s->first % SHADOW_NEAR_WORDS - 1;
	for (i = 0; i < count; i++)
	{
		if (!i || surfaces[i] >> 5 != surfaces[i - 1] >> 5) { shadow_near_number[++j] = surfaces[i] >> 5; shadow_near_bits[j] = 0; }
		shadow_near_bits[j] |= 1ul << (surfaces[i] & 31);
	}
}
/* a shadow begins. TRUE: shadow_near_now is the list near it */
static boolean shadow_near_begin(long object, real_matrix4x3 const *matrix, real radius, long mark)
{
	struct shadow_near_near *s = &shadow_near_near[object & SHADOW_NEAR_NEAR - 1]; struct shadow_near_box box; short clusters[MAXIMUM_CLUSTERS_PER_STRUCTURE], cluster_count = NONE; boolean same = s->object == object && s->mark == mark; int i;

	if (same && s->rest > 0) { s->rest--; return FALSE; }
	if (!(radius > 0.f && radius < 8.f)) return FALSE;
	if (radius * 4.f >= structure_sphere_threshold)
	{
		struct location location; scenario_location_from_point(&location, &matrix->position); if (location.cluster_index == NONE) return FALSE;
		cluster_count = structure_clusters_in_sphere(location.cluster_index, &matrix->position, radius * 4.f, MAXIMUM_CLUSTERS_PER_STRUCTURE, clusters);
		if (cluster_count <= 0 || cluster_count > SHADOW_NEAR_CLUSTERS) return FALSE;
	}
	shadow_near_box_set(&box, matrix, radius);
	if (!same || (s->count != NONE && shadow_near_written - s->first > SHADOW_NEAR_WORDS) || s->cluster_count != cluster_count || (cluster_count > 0 && memcmp(s->clusters, clusters, cluster_count * sizeof(short))) || !shadow_near_inside(&box, &s->box))
	{
		if (same && s->used < 2) { s->used = 2; s->rest = 15; return FALSE; }		/* too fast: it would not pay */
		s->object = object; s->mark = mark; s->used = 0; s->rest = 0; s->cluster_count = cluster_count; if (cluster_count > 0) memcpy(s->clusters, clusters, cluster_count * sizeof(short));
		for (i = 0; i < 3; i++) box.half[i] += SHADOW_NEAR_PAD;
		s->box = box; shadow_near_make(s);
	}
	else if (s->used < 2) s->used++;
	if (s->count == NONE) return FALSE;
	shadow_near_now = s;
	return TRUE;
}
/* the visible ones that reach into the shadow's box, in order; most: too many */
static long shadow_near_list(struct shadow_near_near const *s, struct lamp_box const *b, long *list, long most)
{
	unsigned long const *flags = render.environment_surface_flags; long n = s->first % SHADOW_NEAR_WORDS, last = n + s->count, count = 0, left = 0, index; struct lamp_walk adding; struct lamp_four four; int in, i;

	for (; n < last; n++)
	{
		unsigned long number = shadow_near_number[n], bits = flags[number] & shadow_near_bits[n];
		if (!bits) continue;
		if (count + 32 > most) return most;
		do list[count++] = number * 32 + __builtin_ctzl(bits); while (bits &= bits - 1);
	}
	if (!lamp_table_ready()) return count;
	lamp_walk_set(&adding);
	for (index = 0; (in = lamp_fill(&adding, list, index, count, &four)); index += 4)
	{
		__m128 p[3], out = _mm_set1_ps(1.f); long numbers[4];
		for (i = 0; i < 3; i++) p[i] = _mm_sub_ps(four.c[i], b->back[i]);
		for (i = 0; i < 3; i++) { __m128 q = LAMP_ALONG(p, b->way[i]); out = _mm_min_ps(out, _mm_min_ps(_mm_sub_ps(q, b->low[i]), _mm_sub_ps(b->high[i], q))); }		/* no comparisons: this compiler takes them apart */
		in &= ~_mm_movemask_ps(_mm_add_ps(out, four.r));
		if (!in) continue;
		memcpy(numbers, list + index, (count - index < 4 ? count - index : 4) * sizeof(long));		/* what is left is written over them */
		do list[left++] = numbers[__builtin_ctz(in)]; while (in &= in - 1);
	}
	return left;
}
