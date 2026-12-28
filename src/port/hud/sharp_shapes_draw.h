/* The game's side of sharp_shapes.h; included by rasterizer_xbox_dynavobgeom.c. Option sharp_pictures: 1 meters with a smooth shape, 2 the
   HUD's pictures redrawn. A redrawn picture lies in the texture cache like any other: when its place is needed it goes, the original is
   drawn again, and some seconds later it is made anew. */
#include "port/hud/sharp_shapes.h"
enum {
	HUD_SHARP_PICTURES = 48,
	HUD_SHARP_CYCLES = 500000, /* 0.7 ms of each picture at most */
	HUD_SHARP_AGAIN = 600
};
struct hud_sharp_picture {
	struct bitmap_data const *source;
	struct bitmap_data own;
	short meter, state, x0, y0;
	int row, wait;
	struct hud_sharp_job *job;
}; /* state: 0 nothing yet, 1 being made, 2 there, 3 never */
static struct hud_sharp_picture hud_sharp_pictures[HUD_SHARP_PICTURES];
static struct hud_sharp_job hud_sharp_job;
static struct hud_sharp_picture *hud_sharp_busy;
static int hud_sharp_count, hud_sharp_when;
static unsigned hud_sharp_used;
extern int port_pictures;
IDirect3DBaseTexture8 *port_texture_own(struct bitmap_data *own, long size, long tag_index);
void port_texture_own_end(struct bitmap_data *own);
int hud_sharp_rest; /* until this picture: the texture memory was full. Not drawn, the redrawn pictures are the first to go */
extern struct unseen_picture const *unseen_picture(struct bitmap_data const *bitmap);

static void menu_sharp_forget(void);
static IDirect3DBaseTexture8 *menu_sharp_find(struct bitmap_data const *b, real *to); /* sharp_pictures_draw.h */
void hud_sharp_forget(void) /* another level: its pictures are others */
{
	int i;
	for (i = 0; i < hud_sharp_count; i++)
		if (hud_sharp_pictures[i].own.cache_block_index != NONE) port_texture_own_end(&hud_sharp_pictures[i].own);
	hud_sharp_count = 0;
	hud_sharp_busy = 0;
	menu_sharp_forget();
}
static unsigned long hud_sharp_bits(int v, int other,
	int first) /* the place of a pixel in a texture: the bits of x and y in turn, x first; when one has no more, only the other's */
{
	unsigned long to = 0;
	int bit, at;
	for (bit = 0; bit < 8 && v >> bit; bit++)
		if (v >> bit & 1)
		{
			at = bit + (bit + (first ? 0 : 1) < other ? bit + (first ? 0 : 1) : other);
			to |= 1ul << at;
		}
	return to;
}
static void hud_sharp_read(struct hud_sharp_job *j, int y, unsigned char *to)
{
	unsigned long const *h = j->from;
	unsigned char const *data = (unsigned char const *)(0x80000000 | h[1]);
	int x, lw = h[3] >> 20 & 15, lh = h[3] >> 24 & 15;
	unsigned long row = hud_sharp_bits(y, lw, FALSE);
	for (x = 0; x < j->w; x++)
	{
		unsigned long at = row | hud_sharp_bits(x, lh, TRUE);
		if (j->channels == 1)
			to[x] = data[at];
		else
			((unsigned short *)to)[x] = ((unsigned short const *)data)[at];
	}
}
static void hud_sharp_work(struct hud_sharp_picture *p)
{
	unsigned start = STALL_NOW();
	static unsigned char line[HUD_SHARP_WIDEST * 3 + 64];
	IDirect3DBaseTexture8 *to;
	long pitch;

	if (hud_sharp_when != port_pictures)
	{
		hud_sharp_when = port_pictures;
		hud_sharp_used = 0;
	}
	if (hud_sharp_used >= HUD_SHARP_CYCLES) return;
	if (!p->state)
	{
		struct unseen_picture const *box;
		unsigned long const *h;
		unsigned long kind;

		if (hud_sharp_busy || port_pictures < p->wait) return;
		h = (unsigned long const *)_texture_cache_bitmap_get_hardware_format((struct bitmap_data *)p->source, FALSE, FALSE);
		if (!h || !(box = unseen_picture(p->source))) return;
		kind = h[3] >> 8 & 0xff;
		if (!box->pure || box->x1 <= box->x0 || (kind != 0x01 && kind != 0x1a) || (p->meter && kind == 0x01))
		{
			p->state = 3;
			return;
		}
		hud_sharp_job.w = p->source->width;
		hud_sharp_job.h = p->source->height;
		hud_sharp_job.channels = kind == 0x01 ? 1 : 2;
		hud_sharp_job.meter = p->meter;
		hud_sharp_job.scale = PORT_OUT_H / 480.f;
		hud_sharp_job.line = hud_sharp_read;
		p->x0 = hud_sharp_job.x0 = MAX(box->x0 - 1, 0) & ~7;
		p->y0 = hud_sharp_job.y0 = MAX(box->y0 - 1, 0) & ~7; /* a multiple of 8 is a whole pixel at both scales */
		hud_sharp_job.x1 = MIN(box->x1 + 1, hud_sharp_job.w);
		hud_sharp_job.y1 = MIN(box->y1 + 1, hud_sharp_job.h);
		hud_sharp_begin(&hud_sharp_job);
		pitch = hud_sharp_job.out_w * hud_sharp_job.channels + 63 & ~63;
		p->wait = port_pictures + 90;
		if (!(to = port_texture_own(&p->own, pitch * hud_sharp_job.out_h, p->source->tag_index))) return;
		to->Format = ((hud_sharp_job.channels == 1 ? D3DFMT_LIN_AL8 : D3DFMT_LIN_A8L8) << D3DFORMAT_FORMAT_SHIFT) |
			(1 << D3DFORMAT_MIPMAP_SHIFT) | (2 << D3DFORMAT_DIMENSION_SHIFT) | D3DFORMAT_BORDERSOURCE_COLOR | D3DFORMAT_DMACHANNEL_A;
		to->Size = (pitch / 64 - 1) << D3DSIZE_PITCH_SHIFT | (hud_sharp_job.out_h - 1) << D3DSIZE_HEIGHT_SHIFT | (hud_sharp_job.out_w - 1);
		p->row = 0;
		p->state = 1;
		hud_sharp_busy = p;
	}
	if (hud_sharp_busy != p) return;
	to = (IDirect3DBaseTexture8 *)_texture_cache_bitmap_get_hardware_format(&p->own, FALSE, FALSE);
	hud_sharp_job.from = _texture_cache_bitmap_get_hardware_format((struct bitmap_data *)p->source, FALSE, FALSE);
	if (!to)
	{
		p->state = 0;
		hud_sharp_busy = 0;
		return;
	}
	if (!hud_sharp_job.from)
	{
		port_texture_own_end(&p->own);
		p->state = 0;
		p->wait = port_pictures + 90;
		hud_sharp_busy = 0;
		return;
	} /* nobody draws it any more and its place was needed */
	pitch = hud_sharp_job.out_w * hud_sharp_job.channels + 63 & ~63;
	do {
		hud_sharp_row(&hud_sharp_job, p->row, line);
		memcpy((char *)p->own.base_address + p->row * pitch, line, pitch);
	} while (++p->row < hud_sharp_job.out_h && hud_sharp_used + (STALL_NOW() - start) < HUD_SHARP_CYCLES);
	if (p->row == hud_sharp_job.out_h)
	{
		__asm__ volatile("sfence");
		p->state = 2;
		hud_sharp_busy = 0;
	}
	hud_sharp_used += STALL_NOW() - start;
}
/* the picture to draw instead, or NULL. to[4]: its texture coordinates are u * to[0] + to[1], v * to[2] + to[3], counted in dots */
static IDirect3DBaseTexture8 *hud_sharp_find(
	struct rasterizer_dynamic_screen_geometry_parameters const *q, struct dynamic_screen_vertex const *v, real *to)
{
	int m = q->doing_plasma_effect ? 2 : 0; /* the menu draws its pictures as the third one, with a shimmer */
	struct bitmap_data const *b = q->map[m];
	struct hud_sharp_picture *p;
	IDirect3DBaseTexture8 *t;
	real s = PORT_OUT_H / 480.f, w, h;
	int i, meter = q->meter_parameters != NULL, coloured = b->format == _bitmap_format_dxt3 || b->format == _bitmap_format_dxt5;

	if (m && !coloured) return NULL;
	if (!(port_opt[O_sharp_pictures] & (coloured ? 8 : 2)) || port_pictures < hud_sharp_rest ||
		(PORT_OUT_H != 720 && PORT_OUT_H != 540 && !(coloured && PORT_OUT_H == 480)) || (!m && q->map[1]) || q->map_wrapped[m] ||
		q->map_anchor_screen[m] || q->map_offset[m] || q->offset || port_quad_opaque || !port_full_window() || b->type != _bitmap_type_2d ||
		b->mipmap_count ||
		(coloured ? meter || q->framebuffer_blend_function != _shader_framebuffer_blend_function_alpha_blend
				  : b->width > HUD_SHARP_WIDEST || b->height > HUD_SHARP_WIDEST ||
					(b->format != _bitmap_format_ay8 && b->format != _bitmap_format_a8y8)) ||
		q->map_texture_scale[m].i != 1.f || q->map_texture_scale[m].j != 1.f || q->map_scale[m].i != 1.f || q->map_scale[m].j != 1.f)
		return NULL;
	/* upright, and a dot of it is a dot of 640x480 */
	w = v[1].position.x - v[0].position.x - (v[1].texcoord.x - v[0].texcoord.x) * b->width;
	h = v[2].position.y - v[0].position.y - (v[2].texcoord.y - v[0].texcoord.y) * b->height;
	if (v[0].position.x != v[3].position.x || v[0].position.y != v[1].position.y || v[0].texcoord.x != v[3].texcoord.x ||
		v[0].texcoord.y != v[1].texcoord.y || w > .02f || w < -.02f || h > .02f || h < -.02f)
		return NULL;
	if (coloured) return menu_sharp_find(b, to);
	for (i = 0; i < hud_sharp_count; i++)
		if (hud_sharp_pictures[i].source == b && hud_sharp_pictures[i].meter == meter) break;
	p = hud_sharp_pictures + i;
	if (i == hud_sharp_count)
	{
		if (i == HUD_SHARP_PICTURES || !strstr(tag_get_name(b->tag_index), "ui\\hud\\")) return NULL;
		hud_sharp_count++;
		memset(p, 0, sizeof *p);
		p->source = b;
		p->meter = meter;
		p->own.cache_block_index = NONE;
	}
	if (p->state == 3) return NULL;
	if (p->state < 2)
	{
		hud_sharp_work(
			hud_sharp_busy ? hud_sharp_busy : p); /* one that is not on the screen any more is finished too, the others wait for it */
		if (p->state != 2) return NULL;
	}
	if (!(t = (IDirect3DBaseTexture8 *)_texture_cache_bitmap_get_hardware_format(&p->own, FALSE, FALSE)))
	{
		p->state = 0;
		p->wait = port_pictures + HUD_SHARP_AGAIN;
		return NULL;
	}
	to[0] = b->width * s;
	to[1] = -p->x0 * s + .02f;
	to[2] = b->height * s;
	to[3] = -p->y0 * s + .02f;
	return t;
}

/* The letters: rasterizer_text.c keeps those in use in one texture. At 540 and 720 lines that sheet holds them at the size of the screen. A
   new letter is only made larger, with a filter, and redrawn like the pictures when it is drawn and there is time left in this picture, so
   that a message of many new letters costs no pause. */
static struct {
	unsigned char const *pixels;
	int w, h;
} hud_sharp_letter_from;
static void hud_sharp_letter_line(struct hud_sharp_job *j, int y, unsigned char *to) /* one empty dot all around */
{
	memset(to, 0, j->w);
	if (y > 0 && y <= hud_sharp_letter_from.h)
		memcpy(to + 1, hud_sharp_letter_from.pixels + (y - 1) * hud_sharp_letter_from.w, hud_sharp_letter_from.w);
}
int hud_sharp_letters(void) { return (port_opt[O_sharp_pictures] & 4) && (PORT_OUT_H == 720 || PORT_OUT_H == 540); }
/* put a letter in the sheet (a swizzled A8 texture of 1 << lw by 1 << lh) at x0, y0; FALSE: no time now */
int hud_sharp_letter(unsigned char const *pixels, int w, int h, unsigned long const *sheet, int lw, int lh, int x0, int y0, int sharp)
{
	static struct hud_sharp_job j;
	static unsigned char line[HUD_SHARP_WIDEST * 3 / 2 + 2];
	unsigned start = STALL_NOW();
	unsigned char *data = (unsigned char *)(0x80000000 | sheet[1]);
	int x, y;

	if (hud_sharp_when != port_pictures)
	{
		hud_sharp_when = port_pictures;
		hud_sharp_used = 0;
	}
	if (sharp && hud_sharp_used >= HUD_SHARP_CYCLES) return FALSE;
	hud_sharp_letter_from.pixels = pixels;
	hud_sharp_letter_from.w = w;
	hud_sharp_letter_from.h = h;
	j.w = w + 2;
	j.h = h + 2;
	j.channels = 1;
	j.meter = 0;
	j.scale = PORT_OUT_H / 480.f;
	j.x0 = j.y0 = 1;
	j.x1 = w + 1;
	j.y1 = h + 1;
	j.line = hud_sharp_letter_line;
	hud_sharp_begin(&j);
	for (y = 0; y < j.out_h; y++)
	{
		unsigned long row = hud_sharp_bits(y0 + y, lw, FALSE);

		if (sharp)
			hud_sharp_row(&j, y, line);
		else
		{
			float v = (y + .5f) / j.scale + .5f;
			int iv = (int)v;
			float fv = v - iv;
			unsigned char const *a = hud_sharp_line(&j, iv), *b = hud_sharp_line(&j, iv + 1);
			for (x = 0; x < j.out_w; x++)
			{
				float u = (x + .5f) / j.scale + .5f;
				int iu = (int)u, iu1 = iu + 1 < j.w ? iu + 1 : iu;
				float fu = u - iu;
				line[x] = (unsigned char)((a[iu] * (1.f - fu) + a[iu1] * fu) * (1.f - fv) + (b[iu] * (1.f - fu) + b[iu1] * fu) * fv + .5f);
			}
		}
		for (x = 0; x < j.out_w; x++) data[row | hud_sharp_bits(x0 + x, lh, TRUE)] = line[x];
	}
	__asm__ volatile("sfence");
	hud_sharp_used += STALL_NOW() - start;
	return TRUE;
}
