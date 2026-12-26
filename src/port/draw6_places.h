/* The second half of CDevice::SetStateVB for the game's own corner programs (all made at the start, thrown away at the end; xdk_fast.c includes this): the form and the places of the parts of a corner.
   The library walks sixteen descriptions of 16 bytes for the form and up to sixteen for the places, for every draw. Here what they say is remembered in two or three lines, and places
   that follow one another go out as one command. Only for corners that come from ONE stream; the others the long way. */
static struct place_table { u32 *shader; u16 last, runs; u16 form[16]; struct { u8 first, count; } run[4]; u16 offset[16]; } g_places[32] __attribute__((aligned(32)));
#ifdef SAME	/* flow5_chip.h: what the chip has already is not sent again. Which table and distance its forms came from: then not even compared */
static struct place_table *places_form; static u32 places_stride;
#endif
static __attribute__((noinline)) struct place_table *places_make(struct place_table *t, u32 *shader)
{
	u32 i, k = 0, last, *a; int open = 0;
	if (!(shader[1] & 4)) return 0;		/* the library's own corner processing changes its descriptions */
	for (i = 15, a = shader + 0x120 / 4; i && *a == 2; i--) a -= 4;
#ifdef SAME
	places_form = 0;
#endif
	last = i; t->shader = shader; t->last = last; t->runs = 0;
	for (i = 0, a = shader + 0x28 / 4; i < 16; i++, a += 4)
	{
		if (a[0] || a[1] > 0xffff || a[2] > 0xffff) { t->last = 0xffff; return t; }		/* not for this table */
		t->form[i] = a[2];
		if (i > last || a[2] == 2) { open = 0; continue; }
		if (!open) { if (t->runs == 4) { t->last = 0xffff; return t; } t->run[t->runs].first = i; t->run[t->runs++].count = 0; open = 1; }
		t->run[t->runs - 1].count++; t->offset[k++] = a[1];
	}
	return t;
}
void port_places_forget(void) { u32 i; for (i = 0; i < 32; i++) g_places[i].shader = 0; }	/* when corner programs are made: an address may come back */
FAST struct place_table *places_get(u32 *shader)
{
	struct place_table *t = &g_places[((u32)shader >> 4 ^ (u32)shader >> 9) & 31];
	return LIKELY(t->shader == shader) ? t : places_make(t, shader);
}
/* The same declaration for corners without binormal and tangent (slim8.h): those two are switched off, what follows them lies 8 bytes nearer. All model programs share one declaration, so one table does.
   Known by its last part, the weight, at byte 30, and by the distance of 24 bytes, which no whole model corner has */
static struct place_table g_slim8 __attribute__((aligned(32)));
#define SLIM8_FORM(last, where, stride) ((last) == 6 && (where) == 30 && (stride) == 24)
static __attribute__((noinline)) struct place_table *places_slim(struct place_table const *t)
{
	u32 i;
	g_slim8 = *t; g_slim8.form[2] = g_slim8.form[3] = 2; g_slim8.runs = 2; g_slim8.run[0].first = 0; g_slim8.run[0].count = 2; g_slim8.run[1].first = 4; g_slim8.run[1].count = 3;
	g_slim8.offset[0] = 0; g_slim8.offset[1] = 12; for (i = 2; i < 5; i++) g_slim8.offset[i] = t->offset[i + 2] - 8;
	return &g_slim8;
}
/* f: what must be sent again, after D3D::SetState. 1: all done */
FAST int places_send(u32 f, u32 base)
{
	u32 *shader = (u32 *)D(0x470), *p; struct place_table *t = places_get(shader);
	if (RARE(!t || t->last == 0xffff)) return 0;
	if (SLIM8_FORM(t->last, t->offset[6], STREAM[0].stride)) t = LIKELY(g_slim8.shader) ? &g_slim8 : places_slim(t);
	if (f & 0x80)
	{
		u32 stride = STREAM[0].stride << 8, i;
		f |= 0x300; shader[2] = t->last;
#ifdef SAME
		if (SAME(4) && chip.form_known && places_form == t && places_stride == stride) goto have_form;
		{
			u32 changed = !(SAME(4) && chip.form_known), v;
			for (i = 0; i < 16; i++) { v = stride + t->form[i]; changed |= v ^ chip.form[i]; chip.form[i] = v; }
			chip.form_known = 1; places_form = t; places_stride = stride;
			if (!changed) goto have_form;
		}
#endif
		p = start(); *p++ = 0x401760;
		for (i = 0; i < 16; i += 4) { p[i] = stride + t->form[i]; p[i + 1] = stride + t->form[i + 1]; p[i + 2] = stride + t->form[i + 2]; p[i + 3] = stride + t->form[i + 3]; }
		finish(p + 16);
#ifdef SAME
		have_form:;
#endif
	}
	if (!(f & 0x200) && D(0x598) == base) { D(8) = f; return 1; }
	D(8) = f & 0xbffffd7f; D(0x598) = base;
#ifdef SAME
	if (!SAME(4)) chip.place_known = 0;
#endif
	if (STREAM[0].buffer)
	{
		u32 at = STREAM[0].buffer[1] + STREAM[0].offset + (base ? STREAM[0].stride * base : 0), r; u16 const *o = t->offset;
		p = start();
		for (r = 0; r < t->runs; r++)
		{
			u32 n = t->run[r].count;
#ifdef SAME
			u32 i = t->run[r].first, k, v;
			if (chip.place_known >> i & 1 && chip.place[i] == at + *o)
			{	/* the first is there already, so probably all */
				for (k = 0; k < n; k++, i++)
				{
					v = at + *o++; if (chip.place_known >> i & 1 && chip.place[i] == v) continue;
					chip.place_known |= 1 << i; chip.place[i] = v; p[0] = 0x41720 + 4 * i; p[1] = v; p += 2;
				}
				continue;
			}
			chip.place_known |= ((1 << n) - 1) << i;
			*p++ = n << 18 | (0x1720 + 4 * i);
			{ u32 *there = chip.place + i; do { v = at + *o++; *there++ = v; *p++ = v; } while (--n); }
#else
			*p++ = n << 18 | (0x1720 + 4 * t->run[r].first);
			do *p++ = at + *o++; while (--n);
#endif
		}
		finish(p);
	}
	return 1;
}
