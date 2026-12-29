/* A group of soft sprites is drawn plainly in some squares and with the depth replaced in the others (smoke_depth.h). There a square counts as "replaced" as soon as one sprite of the
   group needs it, and then all of them pay for it: a few distant puffs that touch the ground make the near ones, which cover most of the picture, four times as dear.
   Here the group is cut into parts of sprites that follow each other. Every part has squares of its own; within one the plain and the other squares share no pixel, and the parts are
   drawn one after the other, so every pixel sees the same sprites in the same order. A sprite joins the part before it unless that would replace the depth in too many more squares.
   cloud_layers.h does the same with the squares it leaves over (open: those).
   Option sprite_depths: how many squares more are worth a part (0: off, 2 suggested). Included by smoke_depth.h */
enum { PART_SPRITES = 64, PART_ROWS = 512, PART_LEAST = 8 /* squares to be saved in a group */ };
static struct part_row { unsigned long under, deep; } part_rows[PART_ROWS];
static struct part_sprite { short row; signed char y0, y1; } part_sprites[PART_SPRITES];
static struct { struct transparent_geometry_group const *group; int sprites, count; unsigned char first[PART_SPRITES + 1]; unsigned long shut[SMOKE_H]; /* squares no rectangle may pass over: the dust gathered there is laid already */ } part_plan;
__attribute__((used)) volatile int part_said[4];		/* groups in parts, parts, squares of sprites saved, draws */

static __inline int part_bits(unsigned long v)
{
	v -= v >> 1 & 0x55555555; v = (v & 0x33333333) + (v >> 2 & 0x33333333);
	return (int)(((v + (v >> 4)) & 0x0f0f0f0f) * 0x01010101 >> 24);
}
/* how many squares of sprites are drawn with the depth replaced if exactly `deep` is */
static int part_cost(int from, int to, unsigned long const *deep)
{
	int i, y, sum = 0;
	for (i = from; i < to; i++) { struct part_row const *row = part_rows + part_sprites[i].row - part_sprites[i].y0; for (y = part_sprites[i].y0; y <= part_sprites[i].y1; y++) if (row[y].under & deep[y]) sum += part_bits(row[y].under & deep[y]); }
	return sum;
}
/* all: the squares in which some sprite of the group needs it; open: the only ones to draw in, or 0 */
static __attribute__((noinline)) int part_make(struct transparent_geometry_group const *group, struct smoke_run const *run, unsigned long const *all, unsigned long const *open, int y0, int y1)
{
	unsigned long deep[SMOKE_H]; int i, x, y, n = 0, rows = 0, own = 0, first = 0, before = 0, now, whole, least = 0; __m128 const one = _mm_set1_ps(1.f);

	part_plan.group = 0;
	if (run->count < 2 || run->count > PART_SPRITES) return 0;
	for (i = run->first; i <= run->last; i++) if (smoke_sprites[i].buffer == group->dynamic_vertex_buffer_index)
	{
		struct smoke_sprite const *s = &smoke_sprites[i]; struct part_sprite *to = &part_sprites[n]; struct part_row *row; float const w = s->w * 1.01f + .02f, hide = smoke_covers(s, group); __m128 const far_w = _mm_set1_ps(w); int const known = s->w <= smoke_far && w < smoke_reach;
		if (n++ >= run->count) return 0;
		to->row = rows; to->y0 = 0; to->y1 = -1;
		if (s->x1 < s->x0 || s->y1 < s->y0) continue;
		to->y0 = s->y0; to->y1 = s->y1; if (rows + s->y1 - s->y0 + 1 > PART_ROWS) return 0;
		row = part_rows + rows - s->y0; rows += s->y1 - s->y0 + 1;
		for (y = s->y0; y <= s->y1; y++)
		{
			unsigned long under = (0xffffffff >> (31 - s->x1)) & (0xffffffff << s->x0), behind = 0;
			if (hide > 0.f && smoke_solid_most[y] * hide > 1.f) under &= ~smoke_hidden(s, y, hide);
			if (open) under &= open[y];
			row[y].under = under; row[y].deep = 0;
			if (known && smoke_near_most[y] * w < 1.f) continue;
			if (known) for (x = s->x0 >> 2; x <= s->x1 >> 2; x++) behind |= (unsigned long)_mm_movemask_ps(_mm_sub_ps(_mm_mul_ps(_mm_load_ps(smoke_near[y] + x * 4), far_w), one)) << x * 4;
			row[y].deep = under & ~behind; own += part_bits(row[y].deep);
		}
	}
	if (n != run->count) return 0;		/* some are drawn as more than one */
	whole = part_cost(0, n, all);
	if (whole - own < PART_LEAST) return 0;
	part_plan.count = 0; memset(deep, 0, sizeof deep);
	for (i = 0; i < n; i++)
	{
		struct part_row const *row = part_rows + part_sprites[i].row - part_sprites[i].y0; int const top = part_sprites[i].y0, bottom = part_sprites[i].y1; int needs = 0, here = 0; unsigned long more[SMOKE_H], any = 0;
		if (bottom < top) continue;
		for (y = top; y <= bottom; y++) { more[y] = row[y].deep & ~deep[y]; any |= more[y]; if (row[y].deep) needs += part_bits(row[y].deep); if (row[y].under & (deep[y] | row[y].deep)) here += part_bits(row[y].under & (deep[y] | row[y].deep)); }
		now = before + here;		/* of the sprites before it, only the squares that were plain until now */
		if (any) for (x = first; x < i; x++) { struct part_row const *q = part_rows + part_sprites[x].row - part_sprites[x].y0; int const e = MIN(bottom, part_sprites[x].y1); for (y = MAX(top, part_sprites[x].y0); y <= e; y++) if (q[y].under & more[y]) now += part_bits(q[y].under & more[y]); }
		if (i > first && now - before - needs > SPRITE_DEPTHS)
		{
			part_plan.first[part_plan.count++] = first; least += before; first = i; now = needs;
			memset(deep + y0, 0, (y1 - y0 + 1) * sizeof *deep);
		}
		for (y = top; y <= bottom; y++) deep[y] |= row[y].deep;
		before = now;
	}
	part_plan.first[part_plan.count++] = first; least += before;
	if (whole - least < PART_LEAST) return 0;
	for (y = 0; y < SMOKE_H; y++) part_plan.shut[y] = open && y >= y0 && y <= y1 ? ~open[y] : 0;
	part_plan.first[part_plan.count] = n; part_plan.sprites = n; part_plan.group = group; part_said[0]++; part_said[1] += part_plan.count; part_said[2] += whole - least; smoke_saved += MAX(run->squares - least, 0);
	return 1;
}
static void part_send(struct transparent_geometry_group const *group, int first, int count, long const (*r)[4], int rects, int plainly)
{
	smoke_windows(r, rects, plainly ? 1 : 0x54421);
	rasterizer_draw_dynamic_vertices(first, count, group->dynamic_vertex_buffer_index, 4);
	part_said[3]++;
}
/* these sprites in all squares of own and none of other */
static void part_squares(struct transparent_geometry_group const *group, int first, int count, unsigned long const *own, unsigned long const *other, int y0, int y1, int plainly)
{
	unsigned long left[SMOKE_H]; int x, y, i;
	for (y = y0; y <= y1; y++) left[y] = own[y];
	smoke_rects[0] = 0;
	for (y = y0; y <= y1; y++) while (left[y])
	{
		unsigned long bits, end; int d = y;
		x = __builtin_ctzl(left[y]); end = ~(left[y] >> x); i = end ? MIN(__builtin_ctzl(end), 32 - x) : 32;
		bits = (i == 32 ? 0xffffffff : (1ul << i) - 1) << x; left[y] &= ~bits;
		while (d < y1 && !((other[d + 1] | part_plan.shut[d + 1] | (own[d + 1] & ~left[d + 1])) & bits)) left[++d] &= ~bits;		/* nothing twice, nothing of the other kind */
		smoke_add(0, x, y, x + i - 1, d);
		if (smoke_rects[0] == 8) { part_send(group, first, count, smoke_rect[0], 8, plainly); smoke_rects[0] = 0; }
	}
	if (smoke_rects[0]) part_send(group, first, count, smoke_rect[0], smoke_rects[0], plainly);
}
static __attribute__((noinline)) void part_draw(struct transparent_geometry_group const *group)
{
	unsigned long deep[SMOKE_H], plain[SMOKE_H], some, *d, *p; int k, i, y, sent = 0;
	for (k = 0; k < part_plan.count; k++)
	{
		int const first = part_plan.first[k], end = part_plan.first[k + 1]; int y0 = SMOKE_H, y1 = -1;
		memset(deep, 0, sizeof deep); memset(plain, 0, sizeof plain); some = 0;
		for (i = first; i < end; i++)
		{
			struct part_row const *row = part_rows + part_sprites[i].row - part_sprites[i].y0; if (part_sprites[i].y1 < part_sprites[i].y0) continue;
			y0 = MIN(y0, part_sprites[i].y0); y1 = MAX(y1, part_sprites[i].y1);
			for (y = part_sprites[i].y0; y <= part_sprites[i].y1; y++) { deep[y] |= row[y].deep; plain[y] |= row[y].under; some |= row[y].deep; }
		}
		if (y1 < y0) continue;
		for (y = y0; y <= y1; y++) plain[y] &= ~deep[y];
		if (!some && !sent)		/* Direct3D sends the program with the replaced depth with the first draw: one square is given to it */
		{
			for (y = y0; y <= y1 && !plain[y]; y++) ;
			if (y > y1) continue;
			some = deep[y] = plain[y] & -plain[y]; plain[y] &= ~deep[y];
		}
		if (some) { part_squares(group, first, end - first, deep, plain, y0, y1, 0); sent = 1; }
		part_squares(group, first, end - first, plain, deep, y0, y1, 1);
	}
	part_plan.group = 0;
	d = *(unsigned long **)0x192390; p = ((unsigned long *(__stdcall *)(void *))0x188660)(d);
	*p++ = 0x41e70; *p++ = 0x54421; *d = (unsigned long)p;
	smoke_windows_whole();
}
