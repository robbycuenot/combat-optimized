/* the part of port/chip/corner_lists.c that deals with runs: finding, making and drawing them */
#include "port/models/strips.h"
#ifndef STRIPS_COST
#define STRIPS_COST 2.5f		/* a run must be expected to save so many corners more than its two halves do */
#endif
#ifndef STRIPS_PAYS
#define STRIPS_PAYS 2.f		/* and a part so many for each of its runs */
#endif
enum { STRIPS_PARTS = 768, STRIPS_RUNS = 3072, STRIPS_HEADS = 256 };	/* 16 KB, and 120 KB of runs; 30 KB when only whole parts are asked for */
struct strips_memory { struct strips_part part[STRIPS_PARTS]; unsigned short head[STRIPS_HEADS]; struct strips_run run[1]; };
struct strips_wish strips_wish; static struct strips_memory *strips_m; static int strips_failed, strips_tags, strips_parts, strips_runs, strips_room, strips_job = -1, strips_picture;
static struct { char const *vertices; int at, triangles; } strips_now;	/* the one being cut */
static int strips_step = 32;	/* from one corner to the next: slim_corners.h */
extern int port_pictures;
#ifndef STRIPS_RUN
__attribute__((used)) unsigned long strips_looked;
#endif
#ifdef STRIPS_RUN
#define strips_stats ((u32 *)0x840fff00)
#else
__attribute__((used)) u32 strips_stats[8];	/* parts made, refused, no room, runs drawn, runs left out, lists drawn, lists that were as before, runs kept in memory */
#endif
#ifdef STRIPS_SLOW	/* the check shows no pictures, so they are not counted: every 60 questions are one */
static int strips_asked;
#define STRIPS_PICTURE (strips_asked / 60)
#else
#define STRIPS_PICTURE port_pictures
#endif
#if defined STRIPS_ON && !defined STRIPS_SLOW	/* the check has a few pictures only */
#define STRIPS_BUDGET 100000
#else
#define STRIPS_BUDGET 100		/* triangles in a picture, and only while something new is being cut up */
#endif

#define STRIPS_AT(i) ((float const *)(strips_now.vertices + (u32)(i) * strips_step))
#define STRIPS_BONE(p) ((unsigned char const *)(p))[strips_step - 4]
#define STRIPS_WEIGHT(p) *(short const *)((char const *)(p) + strips_step - 2)
static inline float strips_dot(float const *a, float const *b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }

/* the bone of a triangle of the strip, STRIPS_ALL when there are several, -1 when it has no area; and the direction it faces */
static int strips_triangle(u16 const *s, int i, float *normal)
{
	unsigned a = s[i], b = s[i + 1], c = s[i + 2]; float const *p, *q, *r; float u[3], v[3], l; int k, bone;

	if (a == b || b == c || a == c) return -1;
	if (!(i & 1)) { unsigned t = a; a = b; b = t; }	/* hidden: Direct3D shows the triangles whose corners go round clockwise, so their right-handed normal points AWAY from the eye. Turned, it points
							   out of the model, as the normals kept with the corners do (all 674 parts of b30). Until r50 this was the wrong way round: what faced the eye was left out */
	p = STRIPS_AT(a); q = STRIPS_AT(b); r = STRIPS_AT(c);
	for (k = 0; k < 3; k++) { u[k] = q[k] - p[k]; v[k] = r[k] - p[k]; }
	normal[0] = u[1]*v[2] - u[2]*v[1]; normal[1] = u[2]*v[0] - u[0]*v[2]; normal[2] = u[0]*v[1] - u[1]*v[0];
	l = strips_dot(normal, normal); bone = STRIPS_BONE(p);
	if (STRIPS_WEIGHT(p) != 32767 || STRIPS_WEIGHT(q) != 32767 || STRIPS_WEIGHT(r) != 32767 || STRIPS_BONE(q) != bone || STRIPS_BONE(r) != bone ||
		bone % 3 || bone >= 3 * 64 || !(l > 1e-18f)) return STRIPS_ALL;	/* a sliver: its direction means nothing */
	l = 1.f / __builtin_sqrtf(l); for (k = 0; k < 3; k++) normal[k] *= l;
	return bone / 3;
}

/* the ball and the cone of a stretch of the strip; the corners it is expected to save */
static float strips_measure(struct strips_run *r, u16 const *s, int first, int count, int bone, int whole)
{
	float low[3] = { 1e30f, 1e30f, 1e30f }, high[3] = { -1e30f, -1e30f, -1e30f }, axis[3] = { 0.f, 0.f, 0.f }, n[3], l, least = 2.f, back = -1e30f, far_ = 0.f; int i, j, k, bones;

	r->first = first; r->count = count; r->bone = bone;
	if (bone == STRIPS_ALL) return 0.f;
	for (i = first; i < first + count; i++)
	{
		if ((bones = strips_triangle(s, i, n)) < 0) continue;
		for (j = 0; j < 3; j++) { float const *v = STRIPS_AT(s[i + j]); for (k = 0; k < 3; k++) { if (v[k] < low[k]) low[k] = v[k]; if (v[k] > high[k]) high[k] = v[k]; } }
		for (k = 0; k < 3; k++) axis[k] += n[k];
	}
	for (k = 0; k < 3; k++) r->centre[k] = (low[k] + high[k]) * .5f;
	l = strips_dot(axis, axis); l = l > 1e-6f ? 1.f / __builtin_sqrtf(l) : 0.f; for (k = 0; k < 3; k++) r->axis[k] = axis[k] * l;
	for (i = first; i < first + count; i++)
	{
		float d[3], q;

		if (strips_triangle(s, i, n) < 0) continue;
		for (j = 0; j < 3; j++) { float const *v = STRIPS_AT(s[i + j]); for (k = 0; k < 3; k++) d[k] = r->centre[k] - v[k]; q = strips_dot(d, d); if (q > far_) far_ = q; }
		q = strips_dot(n, r->axis); if (q < least) least = q;
		if (q > .03f) { q = strips_dot(d, n) / q; if (q > back) back = q; }
	}
	r->radius = __builtin_sqrtf(far_) * 1.0001f + .0005f; r->back = 1e30f; r->open = 0.f; l = 1.f;
	if (least > .03f && !whole)
	{	/* .012 and .002 to spare for the chip's rounding */
		l = 1.f - least*least; l = (l > 0.f ? __builtin_sqrtf(l) : 0.f) + .012f;
		if (l < 1.f) { r->back = back + .002f; r->open = __builtin_sqrtf(1.f - l*l) / l; } else l = 1.f;
	}
	return count * ((1.f - l) * .5f + .1f);		/* the tenth: outside of the picture */
}

/* some more triangles; 1 when all is done, -1 when there is no room */
static int strips_cut_some(struct strips_part *p, int budget)
{
	u16 const *s = p->source; int whole = p->key & STRIPS_WHOLE, small = p->key & STRIPS_SMALL;

	while (strips_now.at < strips_now.triangles)
	{
		int first = strips_now.at, end = first, bone = -1, b; float axis[3] = { 0.f, 0.f, 0.f }, n[3]; struct strips_run *r = &p->run[p->runs];

		if (budget <= 0) return 0;
		for (; strips_now.at < strips_now.triangles && strips_now.at - first < (small ? 250 : 64); strips_now.at++)
		{
			if ((b = strips_triangle(s, strips_now.at, n)) < 0) continue;
			if (bone < 0) { bone = b; first = strips_now.at; }
			else if (b != bone || (bone != STRIPS_ALL && !small && !whole && strips_dot(axis, n) < .3f * __builtin_sqrtf(strips_dot(axis, axis)))) break;
			axis[0] += n[0]; axis[1] += n[1]; axis[2] += n[2]; end = strips_now.at + 1;
		}
		budget -= strips_now.at - first + 1;
		if (bone < 0) continue;
		if (small && (p->runs || bone == STRIPS_ALL)) return -1;
		if (p->runs == STRIPS_MOST || strips_runs + p->runs >= strips_room - 1) return -1;
		strips_measure(r, s, first, end - first, bone, whole); p->runs++;
		if (small) continue;
		/* two that are hardly worth more than one become one */
		while (p->runs > 1)
		{
			struct strips_run *a = &p->run[p->runs - 2], *c = a + 1, one; int count = c->first + c->count - a->first; float wa, wc, w;

			if (count > 250) break;
			wa = a->bone == STRIPS_ALL ? 0.f : a->count * (.1f + (a->open > 0.f ? .5f - .5f / __builtin_sqrtf(1.f + a->open*a->open) : 0.f));
			wc = c->bone == STRIPS_ALL ? 0.f : c->count * (.1f + (c->open > 0.f ? .5f - .5f / __builtin_sqrtf(1.f + c->open*c->open) : 0.f));
			w = strips_measure(&one, s, a->first, count, a->bone == c->bone ? a->bone : STRIPS_ALL, whole); budget -= count >> 2;
			if (wa + wc - w >= STRIPS_COST) break;
			*a = one; p->runs--;
		}
	}
	return 1;
}

static void strips_done(struct strips_part *p, int ok)
{
	float worth = 0.f; int i;

	strips_job = -1; p->state = 2;
	if (ok < 0 || !p->runs) { strips_stats[ok < 0 ? 2 : 1]++; return; }
	for (i = 0; i < p->runs; i++) { struct strips_run const *r = &p->run[i]; if (r->bone != STRIPS_ALL) worth += r->count * (.1f + (r->open > 0.f ? .5f - .5f / __builtin_sqrtf(1.f + r->open*r->open) : 0.f)); }
	p->useful = p->key & STRIPS_SMALL || worth >= STRIPS_PAYS * (p->runs + 4);
	if (!p->useful) { strips_stats[1]++; return; }		/* takes no room */
	p->state = 1; strips_runs += p->runs; strips_stats[0]++; strips_stats[7] = strips_runs;
}

struct strips_part const *strips_get(u16 const *source, long corners, char const *vertices, int asked)
{
	struct strips_part *p; u32 key = corners << 4 | asked; u16 *head; int k;

	if (strips_failed || g_lent) return 0;
	if (!strips_m)
	{
		strips_room = STRIPS_OPT(O_model_strips) ? STRIPS_RUNS : STRIPS_PARTS;
#ifdef STRIPS_ON	/* the frozen game cannot give memory */
		{ static u32 memory[(sizeof(struct strips_memory) + STRIPS_RUNS * sizeof(struct strips_run)) / 4]; strips_m = (void *)memory; }
#else
		if (!(strips_m = MmAllocateContiguousMemoryEx(sizeof *strips_m + strips_room * sizeof(struct strips_run), 0, 0x3ffb000, 0x1000, 4))) { strips_failed = 1; port_log("!no memory for runs of models"); return 0; }
#endif
		strips_tags = port_tags_changed - 1;
	}
#ifdef STRIPS_SLOW
	strips_asked++;
#endif
	if (strips_tags != port_tags_changed)
	{	/* another map */
		strips_tags = port_tags_changed; strips_parts = strips_runs = 0; strips_job = -1;
		for (k = 0; k < STRIPS_HEADS; k++) strips_m->head[k] = 0;
	}
	if (strips_job >= 0 && strips_picture != STRIPS_PICTURE)
	{	/* a little more of the one being cut, once a picture */
		strips_picture = STRIPS_PICTURE;
		if ((k = strips_cut_some(&strips_m->part[strips_job], STRIPS_BUDGET))) strips_done(&strips_m->part[strips_job], k);
	}
	head = &strips_m->head[((u32)source >> 4 ^ (u32)source >> 11 ^ key) & (STRIPS_HEADS - 1)];
	for (k = *head; k; k = p->next) if (p = &strips_m->part[k - 1], p->source == source && p->key == key) { if (p->state) return p->state == 1 ? p : 0; goto waiting; }
	if (strips_parts == STRIPS_PARTS) return 0;
	p = &strips_m->part[strips_parts]; p->source = source; p->key = key; p->state = 0; p->next = *head; *head = ++strips_parts;
waiting:
	if (strips_job < 0)
	{
		p->run = &strips_m->run[strips_runs]; p->runs = 0; strips_job = p - strips_m->part; strips_step = (u32)vertices & 1 ? 24 : 32; strips_now.vertices = vertices - ((u32)vertices & 1); strips_now.at = 0; strips_now.triangles = corners - 2; strips_picture = STRIPS_PICTURE;
#if defined STRIPS_ON && !defined STRIPS_SLOW
		strips_done(p, strips_cut_some(p, STRIPS_BUDGET)); return p->state == 1 ? p : 0;
#endif
	}
	return 0;
}

/* the form of a copy: the kind of triangles (2 words), for each run a word that is 0 (nothing for the chip) or a jump, its corners in one command, then the end and the jump back (4). A run stands
   for itself: its first and last corners are there twice or three times, so that what joins it to the next is empty, every triangle starts on an odd or even place as before, and it has an even number */
#define STRIPS_LEAD(r) (2 - ((r)->first & 1))
#define STRIPS_PAIRS(r) (STRIPS_LEAD(r) + (r)->count + 2 + 2 >> 1)
static struct list *strips_copy(struct strips_part const *p, u32 key, u16 *head)
{
	u32 need = 8 + 8, *q; struct list *l; int i;

	for (i = 0; i < p->runs; i++) need += 2 + STRIPS_PAIRS(&p->run[i]);
	if (g_count == LISTS || g_used + need > SPACE)
	{
		if (port_pictures - g_since > 200) { g_emptying = 1; g_since = port_pictures; }
		return 0;
	}
	l = &g_kept[g_count]; q = g_space + g_used; l->source = p->source; l->key = key; l->at = g_used >> 3; l->time = 0;
	*q++ = 0x417fc; *q++ = 6;
	for (i = 0; i < p->runs; i++)
	{
		struct strips_run const *r = &p->run[i]; u16 const *s = p->source + r->first; int lead = STRIPS_LEAD(r), last = r->count + 1, n = STRIPS_PAIRS(r), k;

		*q++ = 0; *q++ = 0x40001800 | n << 18;
		for (k = -lead; n; n--, k += 2) { int a = k < 0 ? 0 : k > last ? last : k, b = k + 1 < 0 ? 0 : k + 1 > last ? last : k + 1; *q++ = s[a] | (u32)s[b] << 16; }
	}
	*q++ = 0x417fc; *q++ = 0; strips_back[g_count] = q - (g_space + g_used); *q++ = 1;
	strips_before[g_count] = 0;
	g_used = ((q - g_space) + 7) & ~7; l->next = *head; *head = ++g_count; port_list_stats[1]++;
	return l;
}

/* the words between the runs are written again unless the same runs were drawn from this copy last time */
static void strips_links(struct list *l, struct strips_part const *p, u32 const *mask)
{
	u32 *q = START(l) + 2, *hole = 0, sum = 0x9e3779b9; int i, drawn = 0;

	if (mask) for (i = 0; i < p->runs + 31 >> 5; i++) { sum = (sum ^ mask[i]) * 0x85ebca6b; sum ^= sum >> 15; }
	sum |= 1;
	if (strips_before[l - g_kept] == sum) { strips_stats[6]++; return; }
	strips_before[l - g_kept] = sum;
	for (i = 0; i < p->runs; i++)
	{
		if (!mask || mask[i >> 5] >> (i & 31) & 1)
		{
			if (hole) { *hole = ((u32)(q + 1) & 0x0fffffff) | 1; hole = 0; }
			*q = 0; drawn++;
		}
		else if (!hole) hole = q;
		q += 2 + STRIPS_PAIRS(&p->run[i]);
	}
	if (hole) *hole = ((u32)q & 0x0fffffff) | 1;
	strips_stats[3] += drawn; strips_stats[4] += p->runs - drawn;
}
