/* The game's side of sharp10.h; included by rasterizer_xbox_dynavobgeom.c. Option sharp10: 1 meters with a smooth shape, 2 the HUD's pictures redrawn.
   A redrawn picture lies in the texture cache like any other: when its place is needed it goes, the original is drawn again, and some seconds later it is made anew. */
#include "sharp10.h"
enum { SHARP10_PICTURES = 48, SHARP10_CYCLES = 500000 /* 0.7 ms of each picture at most */, SHARP10_AGAIN = 600 };
struct sharp10_picture { struct bitmap_data const *source; struct bitmap_data own; short meter, state, x0, y0; int row, wait; struct sharp10_job *job; };	/* state: 0 nothing yet, 1 being made, 2 there, 3 never */
static struct sharp10_picture sharp10_pictures[SHARP10_PICTURES];
static struct sharp10_job sharp10_job; static struct sharp10_picture *sharp10_busy; static int sharp10_count, sharp10_when; static unsigned sharp10_used;
extern int port_pictures; IDirect3DBaseTexture8 *port_texture_own(struct bitmap_data *own, long size, long tag_index); void port_texture_own_end(struct bitmap_data *own);
int sharp10_rest;		/* until this picture: the texture memory was full. Not drawn, the redrawn pictures are the first to go */
extern struct small6_picture const *small6_picture(struct bitmap_data const *bitmap);

static void sharp12_forget(void); static IDirect3DBaseTexture8 *sharp12_find(struct bitmap_data const *b, real *to);		/* sharp12_quad.h */
void sharp10_forget(void)		/* another level: its pictures are others */
{
	int i; for (i = 0; i < sharp10_count; i++) if (sharp10_pictures[i].own.cache_block_index != NONE) port_texture_own_end(&sharp10_pictures[i].own);
	sharp10_count = 0; sharp10_busy = 0; sharp12_forget();
}
static unsigned long sharp10_bits(int v, int other, int first)		/* the place of a pixel in a texture: the bits of x and y in turn, x first; when one has no more, only the other's */
{
	unsigned long to = 0; int bit, at;
	for (bit = 0; bit < 8 && v >> bit; bit++) if (v >> bit & 1) { at = bit + (bit + (first ? 0 : 1) < other ? bit + (first ? 0 : 1) : other); to |= 1ul << at; }
	return to;
}
static void sharp10_read(struct sharp10_job *j, int y, unsigned char *to)
{
	unsigned long const *h = j->from; unsigned char const *data = (unsigned char const *)(0x80000000 | h[1]); int x, lw = h[3] >> 20 & 15, lh = h[3] >> 24 & 15; unsigned long row = sharp10_bits(y, lw, FALSE);
	for (x = 0; x < j->w; x++)
	{
		unsigned long at = row | sharp10_bits(x, lh, TRUE);
		if (j->channels == 1) to[x] = data[at]; else ((unsigned short *)to)[x] = ((unsigned short const *)data)[at];
	}
}
static void sharp10_work(struct sharp10_picture *p)
{
	unsigned start = PACE6_NOW(); static unsigned char line[SHARP10_WIDEST * 3 + 64]; IDirect3DBaseTexture8 *to; long pitch;

	if (sharp10_when != port_pictures) { sharp10_when = port_pictures; sharp10_used = 0; }
	if (sharp10_used >= SHARP10_CYCLES) return;
	if (!p->state)
	{
		struct small6_picture const *box; unsigned long const *h; unsigned long kind;

		if (sharp10_busy || port_pictures < p->wait) return;
		h = (unsigned long const *)_texture_cache_bitmap_get_hardware_format((struct bitmap_data *)p->source, FALSE, FALSE);
		if (!h || !(box = small6_picture(p->source))) return;
		kind = h[3] >> 8 & 0xff;
		if (!box->pure || box->x1 <= box->x0 || (kind != 0x01 && kind != 0x1a) || (p->meter && kind == 0x01)) { p->state = 3; return; }
		sharp10_job.w = p->source->width; sharp10_job.h = p->source->height; sharp10_job.channels = kind == 0x01 ? 1 : 2; sharp10_job.meter = p->meter; sharp10_job.scale = PORT_OUT_H / 480.f; sharp10_job.line = sharp10_read;
		p->x0 = sharp10_job.x0 = MAX(box->x0 - 1, 0) & ~7; p->y0 = sharp10_job.y0 = MAX(box->y0 - 1, 0) & ~7;		/* a multiple of 8 is a whole pixel at both scales */
		sharp10_job.x1 = MIN(box->x1 + 1, sharp10_job.w); sharp10_job.y1 = MIN(box->y1 + 1, sharp10_job.h); sharp10_begin(&sharp10_job);
		pitch = sharp10_job.out_w * sharp10_job.channels + 63 & ~63;
		p->wait = port_pictures + 90;
		if (!(to = port_texture_own(&p->own, pitch * sharp10_job.out_h, p->source->tag_index))) return;
		to->Format = ((sharp10_job.channels == 1 ? D3DFMT_LIN_AL8 : D3DFMT_LIN_A8L8) << D3DFORMAT_FORMAT_SHIFT) | (1 << D3DFORMAT_MIPMAP_SHIFT) | (2 << D3DFORMAT_DIMENSION_SHIFT) | D3DFORMAT_BORDERSOURCE_COLOR | D3DFORMAT_DMACHANNEL_A;
		to->Size = (pitch / 64 - 1) << D3DSIZE_PITCH_SHIFT | (sharp10_job.out_h - 1) << D3DSIZE_HEIGHT_SHIFT | (sharp10_job.out_w - 1);
		p->row = 0; p->state = 1; sharp10_busy = p;
	}
	if (sharp10_busy != p) return;
	to = (IDirect3DBaseTexture8 *)_texture_cache_bitmap_get_hardware_format(&p->own, FALSE, FALSE);
	sharp10_job.from = _texture_cache_bitmap_get_hardware_format((struct bitmap_data *)p->source, FALSE, FALSE);
	if (!to) { p->state = 0; sharp10_busy = 0; return; }
	if (!sharp10_job.from) { port_texture_own_end(&p->own); p->state = 0; p->wait = port_pictures + 90; sharp10_busy = 0; return; }		/* nobody draws it any more and its place was needed */
	pitch = sharp10_job.out_w * sharp10_job.channels + 63 & ~63;
	do
	{
		sharp10_row(&sharp10_job, p->row, line);
		memcpy((char *)p->own.base_address + p->row * pitch, line, pitch);
	}
	while (++p->row < sharp10_job.out_h && sharp10_used + (PACE6_NOW() - start) < SHARP10_CYCLES);
	if (p->row == sharp10_job.out_h) { __asm__ volatile("sfence"); p->state = 2; sharp10_busy = 0; }
	sharp10_used += PACE6_NOW() - start;
}
/* the picture to draw instead, or NULL. to[4]: its texture coordinates are u * to[0] + to[1], v * to[2] + to[3], counted in dots */
static IDirect3DBaseTexture8 *sharp10_find(struct rasterizer_dynamic_screen_geometry_parameters const *q, struct dynamic_screen_vertex const *v, real *to)
{
	int m = q->doing_plasma_effect ? 2 : 0;		/* the menu draws its pictures as the third one, with a shimmer */ struct bitmap_data const *b = q->map[m]; struct sharp10_picture *p; IDirect3DBaseTexture8 *t; real s = PORT_OUT_H / 480.f, w, h; int i, meter = q->meter_parameters != NULL, coloured = b->format == _bitmap_format_dxt3 || b->format == _bitmap_format_dxt5;

	if (m && !coloured) return NULL;
	if (!(port_opt[O_sharp10] & (coloured ? 8 : 2)) || port_pictures < sharp10_rest || (PORT_OUT_H != 720 && PORT_OUT_H != 540 && !(coloured && PORT_OUT_H == 480)) || (!m && q->map[1]) || q->map_wrapped[m] || q->map_anchor_screen[m] || q->map_offset[m] || q->offset || port_quad_opaque || !port_full_window() ||
		b->type != _bitmap_type_2d || b->mipmap_count || (coloured ? meter || q->framebuffer_blend_function != _shader_framebuffer_blend_function_alpha_blend : b->width > SHARP10_WIDEST || b->height > SHARP10_WIDEST || (b->format != _bitmap_format_ay8 && b->format != _bitmap_format_a8y8)) ||
		q->map_texture_scale[m].i != 1.f || q->map_texture_scale[m].j != 1.f || q->map_scale[m].i != 1.f || q->map_scale[m].j != 1.f) return NULL;
	/* upright, and a dot of it is a dot of 640x480 */
	w = v[1].position.x - v[0].position.x - (v[1].texcoord.x - v[0].texcoord.x) * b->width; h = v[2].position.y - v[0].position.y - (v[2].texcoord.y - v[0].texcoord.y) * b->height;
	if (v[0].position.x != v[3].position.x || v[0].position.y != v[1].position.y || v[0].texcoord.x != v[3].texcoord.x || v[0].texcoord.y != v[1].texcoord.y || w > .02f || w < -.02f || h > .02f || h < -.02f) return NULL;
	if (coloured) return sharp12_find(b, to);
	for (i = 0; i < sharp10_count; i++) if (sharp10_pictures[i].source == b && sharp10_pictures[i].meter == meter) break;
	p = sharp10_pictures + i;
	if (i == sharp10_count)
	{
		if (i == SHARP10_PICTURES || !strstr(tag_get_name(b->tag_index), "ui\\hud\\")) return NULL;
		sharp10_count++; memset(p, 0, sizeof *p); p->source = b; p->meter = meter; p->own.cache_block_index = NONE;
	}
	if (p->state == 3) return NULL;
	if (p->state < 2) { sharp10_work(sharp10_busy ? sharp10_busy : p); /* one that is not on the screen any more is finished too, the others wait for it */ if (p->state != 2) return NULL; }
	if (!(t = (IDirect3DBaseTexture8 *)_texture_cache_bitmap_get_hardware_format(&p->own, FALSE, FALSE))) { p->state = 0; p->wait = port_pictures + SHARP10_AGAIN; return NULL; }
	to[0] = b->width * s; to[1] = -p->x0 * s + .02f; to[2] = b->height * s; to[3] = -p->y0 * s + .02f;
	return t;
}

/* The letters: rasterizer_text.c keeps those in use in one texture. At 540 and 720 lines that sheet holds them at the size of the screen. A new letter is only made larger, with a filter,
   and redrawn like the pictures when it is drawn and there is time left in this picture, so that a message of many new letters costs no pause. */
static struct { unsigned char const *pixels; int w, h; } sharp10_letter_from;
static void sharp10_letter_line(struct sharp10_job *j, int y, unsigned char *to)		/* one empty dot all around */
{
	memset(to, 0, j->w); if (y > 0 && y <= sharp10_letter_from.h) memcpy(to + 1, sharp10_letter_from.pixels + (y - 1) * sharp10_letter_from.w, sharp10_letter_from.w);
}
int sharp10_letters(void) { return (port_opt[O_sharp10] & 4) && (PORT_OUT_H == 720 || PORT_OUT_H == 540); }
/* put a letter in the sheet (a swizzled A8 texture of 1 << lw by 1 << lh) at x0, y0; FALSE: no time now */
int sharp10_letter(unsigned char const *pixels, int w, int h, unsigned long const *sheet, int lw, int lh, int x0, int y0, int sharp)
{
	static struct sharp10_job j; static unsigned char line[SHARP10_WIDEST * 3 / 2 + 2]; unsigned start = PACE6_NOW(); unsigned char *data = (unsigned char *)(0x80000000 | sheet[1]); int x, y;

	if (sharp10_when != port_pictures) { sharp10_when = port_pictures; sharp10_used = 0; }
	if (sharp && sharp10_used >= SHARP10_CYCLES) return FALSE;
	sharp10_letter_from.pixels = pixels; sharp10_letter_from.w = w; sharp10_letter_from.h = h;
	j.w = w + 2; j.h = h + 2; j.channels = 1; j.meter = 0; j.scale = PORT_OUT_H / 480.f; j.x0 = j.y0 = 1; j.x1 = w + 1; j.y1 = h + 1; j.line = sharp10_letter_line; sharp10_begin(&j);
	for (y = 0; y < j.out_h; y++)
	{
		unsigned long row = sharp10_bits(y0 + y, lw, FALSE);

		if (sharp) sharp10_row(&j, y, line);
		else
		{
			float v = (y + .5f) / j.scale + .5f; int iv = (int)v; float fv = v - iv; unsigned char const *a = sharp10_line(&j, iv), *b = sharp10_line(&j, iv + 1);
			for (x = 0; x < j.out_w; x++)
			{
				float u = (x + .5f) / j.scale + .5f; int iu = (int)u, iu1 = iu + 1 < j.w ? iu + 1 : iu; float fu = u - iu;
				line[x] = (unsigned char)((a[iu] * (1.f - fu) + a[iu1] * fu) * (1.f - fv) + (b[iu] * (1.f - fu) + b[iu1] * fu) * fv + .5f);
			}
		}
		for (x = 0; x < j.out_w; x++) data[row | sharp10_bits(x0 + x, lh, TRUE)] = line[x];
	}
	__asm__ volatile("sfence");
	sharp10_used += PACE6_NOW() - start;
	return TRUE;
}
