/* the part of port/lists.c that deals with runs: finding, making and drawing them */
#include "body5_pieces.h"
#ifndef BODY5_COST
#define BODY5_COST 2.5f		/* a run must be expected to save so many corners more than its two halves do */
#endif
#ifndef BODY5_PAYS
#define BODY5_PAYS 2.f		/* and a part so many for each of its runs */
#endif
enum { BODY5_PARTS = 768, BODY5_RUNS = 3072, BODY5_HEADS = 256 };	/* 16 KB, and 120 KB of runs; 30 KB when only whole parts are asked for */
struct body5_memory { struct body5_part part[BODY5_PARTS]; unsigned short head[BODY5_HEADS]; struct body5_run run[1]; };
struct body5_wish body5_wish; static struct body5_memory *body5_m; static int body5_failed, body5_tags, body5_parts, body5_runs, body5_room, body5_job = -1, body5_picture;
static struct { char const *vertices; int at, triangles; } body5_now;	/* the one being cut */
static int body5_step = 32;	/* from one corner to the next: slim8.h */
extern int port_pictures;
#ifndef BODY5_RUN
__attribute__((used)) unsigned long body5_looked;
#endif
#ifdef BODY5_RUN
#define body5_stats ((u32 *)0x840fff00)
#else
__attribute__((used)) u32 body5_stats[8];	/* parts made, refused, no room, runs drawn, runs left out, lists drawn, lists that were as before, runs kept in memory */
#endif
#ifdef BODY5_SLOW	/* the check shows no pictures, so they are not counted: every 60 questions are one */
static int body5_asked;
#define BODY5_PICTURE (body5_asked / 60)
#else
#define BODY5_PICTURE port_pictures
#endif
#if defined BODY5_ON && !defined BODY5_SLOW	/* the check has a few pictures only */
#define BODY5_BUDGET 100000
#else
#define BODY5_BUDGET 100		/* triangles in a picture, and only while something new is being cut up */
#endif

#define BODY5_AT(i) ((float const *)(body5_now.vertices + (u32)(i) * body5_step))
#define BODY5_BONE(p) ((unsigned char const *)(p))[body5_step - 4]
#define BODY5_WEIGHT(p) *(short const *)((char const *)(p) + body5_step - 2)
static inline float body5_dot(float const *a, float const *b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }

/* the bone of a triangle of the strip, BODY5_ALL when there are several, -1 when it has no area; and the direction it faces */
static int body5_triangle(u16 const *s, int i, float *normal)
{
	unsigned a = s[i], b = s[i + 1], c = s[i + 2]; float const *p, *q, *r; float u[3], v[3], l; int k, bone;

	if (a == b || b == c || a == c) return -1;
	if (!(i & 1)) { unsigned t = a; a = b; b = t; }	/* chip7: Direct3D shows the triangles whose corners go round clockwise, so their right-handed normal points AWAY from the eye. Turned, it points
							   out of the model, as the normals kept with the corners do (all 674 parts of b30). Until r50 this was the wrong way round: what faced the eye was left out */
	p = BODY5_AT(a); q = BODY5_AT(b); r = BODY5_AT(c);
	for (k = 0; k < 3; k++) { u[k] = q[k] - p[k]; v[k] = r[k] - p[k]; }
	normal[0] = u[1]*v[2] - u[2]*v[1]; normal[1] = u[2]*v[0] - u[0]*v[2]; normal[2] = u[0]*v[1] - u[1]*v[0];
	l = body5_dot(normal, normal); bone = BODY5_BONE(p);
	if (BODY5_WEIGHT(p) != 32767 || BODY5_WEIGHT(q) != 32767 || BODY5_WEIGHT(r) != 32767 || BODY5_BONE(q) != bone || BODY5_BONE(r) != bone ||
		bone % 3 || bone >= 3 * 64 || !(l > 1e-18f)) return BODY5_ALL;	/* a sliver: its direction means nothing */
	l = 1.f / __builtin_sqrtf(l); for (k = 0; k < 3; k++) normal[k] *= l;
	return bone / 3;
}

/* the ball and the cone of a stretch of the strip; the corners it is expected to save */
static float body5_measure(struct body5_run *r, u16 const *s, int first, int count, int bone, int whole)
{
	float low[3] = { 1e30f, 1e30f, 1e30f }, high[3] = { -1e30f, -1e30f, -1e30f }, axis[3] = { 0.f, 0.f, 0.f }, n[3], l, least = 2.f, back = -1e30f, far_ = 0.f; int i, j, k, bones;

	r->first = first; r->count = count; r->bone = bone;
	if (bone == BODY5_ALL) return 0.f;
	for (i = first; i < first + count; i++)
	{
		if ((bones = body5_triangle(s, i, n)) < 0) continue;
		for (j = 0; j < 3; j++) { float const *v = BODY5_AT(s[i + j]); for (k = 0; k < 3; k++) { if (v[k] < low[k]) low[k] = v[k]; if (v[k] > high[k]) high[k] = v[k]; } }
		for (k = 0; k < 3; k++) axis[k] += n[k];
	}
	for (k = 0; k < 3; k++) r->centre[k] = (low[k] + high[k]) * .5f;
	l = body5_dot(axis, axis); l = l > 1e-6f ? 1.f / __builtin_sqrtf(l) : 0.f; for (k = 0; k < 3; k++) r->axis[k] = axis[k] * l;
	for (i = first; i < first + count; i++)
	{
		float d[3], q;

		if (body5_triangle(s, i, n) < 0) continue;
		for (j = 0; j < 3; j++) { float const *v = BODY5_AT(s[i + j]); for (k = 0; k < 3; k++) d[k] = r->centre[k] - v[k]; q = body5_dot(d, d); if (q > far_) far_ = q; }
		q = body5_dot(n, r->axis); if (q < least) least = q;
		if (q > .03f) { q = body5_dot(d, n) / q; if (q > back) back = q; }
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
static int body5_cut_some(struct body5_part *p, int budget)
{
	u16 const *s = p->source; int whole = p->key & BODY5_WHOLE, small = p->key & BODY5_SMALL;

	while (body5_now.at < body5_now.triangles)
	{
		int first = body5_now.at, end = first, bone = -1, b; float axis[3] = { 0.f, 0.f, 0.f }, n[3]; struct body5_run *r = &p->run[p->runs];

		if (budget <= 0) return 0;
		for (; body5_now.at < body5_now.triangles && body5_now.at - first < (small ? 250 : 64); body5_now.at++)
		{
			if ((b = body5_triangle(s, body5_now.at, n)) < 0) continue;
			if (bone < 0) { bone = b; first = body5_now.at; }
			else if (b != bone || (bone != BODY5_ALL && !small && !whole && body5_dot(axis, n) < .3f * __builtin_sqrtf(body5_dot(axis, axis)))) break;
			axis[0] += n[0]; axis[1] += n[1]; axis[2] += n[2]; end = body5_now.at + 1;
		}
		budget -= body5_now.at - first + 1;
		if (bone < 0) continue;
		if (small && (p->runs || bone == BODY5_ALL)) return -1;
		if (p->runs == BODY5_MOST || body5_runs + p->runs >= body5_room - 1) return -1;
		body5_measure(r, s, first, end - first, bone, whole); p->runs++;
		if (small) continue;
		/* two that are hardly worth more than one become one */
		while (p->runs > 1)
		{
			struct body5_run *a = &p->run[p->runs - 2], *c = a + 1, one; int count = c->first + c->count - a->first; float wa, wc, w;

			if (count > 250) break;
			wa = a->bone == BODY5_ALL ? 0.f : a->count * (.1f + (a->open > 0.f ? .5f - .5f / __builtin_sqrtf(1.f + a->open*a->open) : 0.f));
			wc = c->bone == BODY5_ALL ? 0.f : c->count * (.1f + (c->open > 0.f ? .5f - .5f / __builtin_sqrtf(1.f + c->open*c->open) : 0.f));
			w = body5_measure(&one, s, a->first, count, a->bone == c->bone ? a->bone : BODY5_ALL, whole); budget -= count >> 2;
			if (wa + wc - w >= BODY5_COST) break;
			*a = one; p->runs--;
		}
	}
	return 1;
}

static void body5_done(struct body5_part *p, int ok)
{
	float worth = 0.f; int i;

	body5_job = -1; p->state = 2;
	if (ok < 0 || !p->runs) { body5_stats[ok < 0 ? 2 : 1]++; return; }
	for (i = 0; i < p->runs; i++) { struct body5_run const *r = &p->run[i]; if (r->bone != BODY5_ALL) worth += r->count * (.1f + (r->open > 0.f ? .5f - .5f / __builtin_sqrtf(1.f + r->open*r->open) : 0.f)); }
	p->useful = p->key & BODY5_SMALL || worth >= BODY5_PAYS * (p->runs + 4);
	if (!p->useful) { body5_stats[1]++; return; }		/* takes no room */
	p->state = 1; body5_runs += p->runs; body5_stats[0]++; body5_stats[7] = body5_runs;
}

struct body5_part const *body5_get(u16 const *source, long corners, char const *vertices, int asked)
{
	struct body5_part *p; u32 key = corners << 4 | asked; u16 *head; int k;

	if (body5_failed || g_lent) return 0;
	if (!body5_m)
	{
		body5_room = BODY5_OPT(O_body5_pieces) ? BODY5_RUNS : BODY5_PARTS;
#ifdef BODY5_ON	/* the frozen game cannot give memory */
		{ static u32 memory[(sizeof(struct body5_memory) + BODY5_RUNS * sizeof(struct body5_run)) / 4]; body5_m = (void *)memory; }
#else
		if (!(body5_m = MmAllocateContiguousMemoryEx(sizeof *body5_m + body5_room * sizeof(struct body5_run), 0, 0x3ffb000, 0x1000, 4))) { body5_failed = 1; port_log("no memory for runs of models"); return 0; }
#endif
		body5_tags = port_tags_changed - 1;
	}
#ifdef BODY5_SLOW
	body5_asked++;
#endif
	if (body5_tags != port_tags_changed)
	{	/* another map */
		body5_tags = port_tags_changed; body5_parts = body5_runs = 0; body5_job = -1;
		for (k = 0; k < BODY5_HEADS; k++) body5_m->head[k] = 0;
	}
	if (body5_job >= 0 && body5_picture != BODY5_PICTURE)
	{	/* a little more of the one being cut, once a picture */
		body5_picture = BODY5_PICTURE;
		if ((k = body5_cut_some(&body5_m->part[body5_job], BODY5_BUDGET))) body5_done(&body5_m->part[body5_job], k);
	}
	head = &body5_m->head[((u32)source >> 4 ^ (u32)source >> 11 ^ key) & (BODY5_HEADS - 1)];
	for (k = *head; k; k = p->next) if (p = &body5_m->part[k - 1], p->source == source && p->key == key) { if (p->state) return p->state == 1 ? p : 0; goto waiting; }
	if (body5_parts == BODY5_PARTS) return 0;
	p = &body5_m->part[body5_parts]; p->source = source; p->key = key; p->state = 0; p->next = *head; *head = ++body5_parts;
waiting:
	if (body5_job < 0)
	{
		p->run = &body5_m->run[body5_runs]; p->runs = 0; body5_job = p - body5_m->part; body5_step = (u32)vertices & 1 ? 24 : 32; body5_now.vertices = vertices - ((u32)vertices & 1); body5_now.at = 0; body5_now.triangles = corners - 2; body5_picture = BODY5_PICTURE;
#if defined BODY5_ON && !defined BODY5_SLOW
		body5_done(p, body5_cut_some(p, BODY5_BUDGET)); return p->state == 1 ? p : 0;
#endif
	}
	return 0;
}

/* the form of a copy: the kind of triangles (2 words), for each run a word that is 0 (nothing for the chip) or a jump, its corners in one command, then the end and the jump back (4). A run stands
   for itself: its first and last corners are there twice or three times, so that what joins it to the next is empty, every triangle starts on an odd or even place as before, and it has an even number */
#define BODY5_LEAD(r) (2 - ((r)->first & 1))
#define BODY5_PAIRS(r) (BODY5_LEAD(r) + (r)->count + 2 + 2 >> 1)
static struct list *body5_copy(struct body5_part const *p, u32 key, u16 *head)
{
	u32 need = 8 + 8, *q; struct list *l; int i;

	for (i = 0; i < p->runs; i++) need += 2 + BODY5_PAIRS(&p->run[i]);
	if (g_count == LISTS || g_used + need > SPACE)
	{
		if (port_pictures - g_since > 200) { g_emptying = 1; g_since = port_pictures; }
		return 0;
	}
	l = &g_kept[g_count]; q = g_space + g_used; l->source = p->source; l->key = key; l->at = g_used >> 3; l->time = 0;
	*q++ = 0x417fc; *q++ = 6;
	for (i = 0; i < p->runs; i++)
	{
		struct body5_run const *r = &p->run[i]; u16 const *s = p->source + r->first; int lead = BODY5_LEAD(r), last = r->count + 1, n = BODY5_PAIRS(r), k;

		*q++ = 0; *q++ = 0x40001800 | n << 18;
		for (k = -lead; n; n--, k += 2) { int a = k < 0 ? 0 : k > last ? last : k, b = k + 1 < 0 ? 0 : k + 1 > last ? last : k + 1; *q++ = s[a] | (u32)s[b] << 16; }
	}
	*q++ = 0x417fc; *q++ = 0; body5_back[g_count] = q - (g_space + g_used); *q++ = 1;
	body5_before[g_count] = 0;
	g_used = ((q - g_space) + 7) & ~7; l->next = *head; *head = ++g_count; port_list_stats[1]++;
	return l;
}

/* the words between the runs are written again unless the same runs were drawn from this copy last time */
static void body5_links(struct list *l, struct body5_part const *p, u32 const *mask)
{
	u32 *q = START(l) + 2, *hole = 0, sum = 0x9e3779b9; int i, drawn = 0;

	if (mask) for (i = 0; i < p->runs + 31 >> 5; i++) { sum = (sum ^ mask[i]) * 0x85ebca6b; sum ^= sum >> 15; }
	sum |= 1;
	if (body5_before[l - g_kept] == sum) { body5_stats[6]++; return; }
	body5_before[l - g_kept] = sum;
	for (i = 0; i < p->runs; i++)
	{
		if (!mask || mask[i >> 5] >> (i & 31) & 1)
		{
			if (hole) { *hole = ((u32)(q + 1) & 0x0fffffff) | 1; hole = 0; }
			*q = 0; drawn++;
		}
		else if (!hole) hole = q;
		q += 2 + BODY5_PAIRS(&p->run[i]);
	}
	if (hole) *hole = ((u32)q & 0x0fffffff) | 1;
	body5_stats[3] += drawn; body5_stats[4] += p->runs - drawn;
}
