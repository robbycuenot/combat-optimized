/* The game's side of sharp_pictures.h; included by rasterizer_xbox_dynavobgeom.c after hud_sharp_quad.h. Option sharp_pictures, bit 8.
   Like the redrawn pictures of the HUD they lie in the texture cache and are the first to go when their place is needed. */
#include "port/menu/sharp_pictures.h"
enum {
	MENU_SHARP_PICTURES = 32,
	MENU_SHARP_CYCLES = 2000000, /* 2.7 ms of a picture at most, while one is being made */
	MENU_SHARP_LARGEST = 0x1a0000
};
void *port_first_start_open(int size, unsigned long *info);
int port_first_start_read(void *h, unsigned long at, void *to, unsigned long n);
void port_first_start_close(void *h); /* first_start.c: the logo, drawn from its shapes */
static void *menu_sharp_file;
static unsigned long menu_sharp_info[4], menu_sharp_at;
struct menu_sharp_picture {
	struct bitmap_data const *source;
	struct bitmap_data own;
	int state, wait, x0, y0;
}; /* state: 0 nothing yet, 1 being made, 2 there, 3 never */
static struct menu_sharp_picture menu_sharp_pictures[MENU_SHARP_PICTURES], *menu_sharp_busy;
static struct menu_sharp_job menu_sharp_now;
static int menu_sharp_count, menu_sharp_full;
int menu_sharp_made;

static void menu_sharp_forget(void)
{
	int i;
	if (menu_sharp_file)
	{
		port_first_start_close(menu_sharp_file);
		menu_sharp_file = NULL;
	}
	for (i = 0; i < menu_sharp_count; i++)
		if (menu_sharp_pictures[i].own.cache_block_index != NONE) port_texture_own_end(&menu_sharp_pictures[i].own);
	menu_sharp_count = menu_sharp_full = 0;
	menu_sharp_busy = 0;
}
void port_menu_sharp_frame(void) /* between two pictures */
{
	if (menu_sharp_full) menu_sharp_forget();
}
static void menu_sharp_work(struct menu_sharp_picture *p)
{
	unsigned start = STALL_NOW();
	static int when;
	static unsigned char line[MENU_SHARP_STRIP * 3 / 2 * 4];
	unsigned long const *h;
	IDirect3DBaseTexture8 *to;
	struct menu_sharp_job *j = &menu_sharp_now;
	long pitch;

	if (when == port_pictures) return;
	if (!p->state && (menu_sharp_busy || port_pictures < p->wait)) return;
	if (!p->state && strstr(tag_get_name(p->source->tag_index), "main_menu\\halo_logo") &&
		(menu_sharp_file = port_first_start_open(port_size_shown(), menu_sharp_info)))
	{
		p->wait = port_pictures + 30;
		p->x0 = p->y0 = 0;
		if (menu_sharp_info[3] > MENU_SHARP_LARGEST || !(to = port_texture_own(&p->own, menu_sharp_info[3], p->source->tag_index)))
		{
			port_first_start_close(menu_sharp_file);
			menu_sharp_file = NULL;
			return;
		}
		to->Format = (D3DFMT_LIN_A8R8G8B8 << D3DFORMAT_FORMAT_SHIFT) | (1 << D3DFORMAT_MIPMAP_SHIFT) | (2 << D3DFORMAT_DIMENSION_SHIFT) |
			D3DFORMAT_BORDERSOURCE_COLOR | D3DFORMAT_DMACHANNEL_A;
		to->Size = (menu_sharp_info[2] / 64 - 1) << D3DSIZE_PITCH_SHIFT | (menu_sharp_info[1] - 1) << D3DSIZE_HEIGHT_SHIFT |
			(menu_sharp_info[0] - 1);
		p->state = 1;
		menu_sharp_busy = p;
		menu_sharp_at = 0;
		return;
	}
	if (menu_sharp_file && menu_sharp_busy == p) /* read in pieces, one a picture */
	{
		unsigned long n = menu_sharp_info[3] - menu_sharp_at;
		if (n > 0x40000) n = 0x40000;
		when = port_pictures;
		if (!_texture_cache_bitmap_get_hardware_format(&p->own, FALSE, FALSE))
			p->state = 0;
		else if (!port_first_start_read(menu_sharp_file, menu_sharp_at, (char *)p->own.base_address + menu_sharp_at, n))
		{
			port_texture_own_end(&p->own);
			p->state = 0;
			p->wait = port_pictures + 600;
		}
		else if ((menu_sharp_at += n) == menu_sharp_info[3])
		{
			p->state = 2;
			menu_sharp_made++;
		}
		if (p->state != 1)
		{
			port_first_start_close(menu_sharp_file);
			menu_sharp_file = NULL;
			menu_sharp_busy = 0;
		}
		return;
	}
	if (PORT_OUT_H == 480)
	{ /* only the logo is better than the original there */
		p->state = 3;
		return;
	}
	h = (unsigned long const *)_texture_cache_bitmap_get_hardware_format((struct bitmap_data *)p->source, FALSE, FALSE);
	if (!p->state)
	{
		if (!h) return;
		if ((h[3] >> 8 & 0xff) != (p->source->format == _bitmap_format_dxt5 ? 0x0f : 0x0e) || 1 << (h[3] >> 20 & 15) != p->source->width ||
			1 << (h[3] >> 24 & 15) != p->source->height)
		{
			p->state = 3;
			return;
		}
		j->data = (unsigned char const *)(0x80000000 | h[1]);
		j->w = p->source->width;
		j->h = p->source->height;
		j->five = p->source->format == _bitmap_format_dxt5;
		if (PORT_OUT_H == 720)
		{
			j->num = 3;
			j->den = 2;
		}
		else
		{
			j->num = 9;
			j->den = 8;
		}
		if (!menu_sharp_begin(j))
		{
			p->state = 3;
			return;
		}
		pitch = j->out_w * 4 + 63 & ~63;
		if (pitch * j->out_h > MENU_SHARP_LARGEST)
		{
			p->state = 3;
			return;
		}
		p->wait = port_pictures + 90;
		p->x0 = j->x0;
		p->y0 = j->y0;
		if (!(to = port_texture_own(&p->own, pitch * j->out_h, p->source->tag_index))) return;
		to->Format = (D3DFMT_LIN_A8R8G8B8 << D3DFORMAT_FORMAT_SHIFT) | (1 << D3DFORMAT_MIPMAP_SHIFT) | (2 << D3DFORMAT_DIMENSION_SHIFT) |
			D3DFORMAT_BORDERSOURCE_COLOR | D3DFORMAT_DMACHANNEL_A;
		to->Size = (pitch / 64 - 1) << D3DSIZE_PITCH_SHIFT | (j->out_h - 1) << D3DSIZE_HEIGHT_SHIFT | (j->out_w - 1);
		p->state = 1;
		menu_sharp_busy = p;
	}
	if (menu_sharp_busy != p) return;
	if (!_texture_cache_bitmap_get_hardware_format(&p->own, FALSE, FALSE))
	{
		p->state = 0;
		menu_sharp_busy = 0;
		return;
	}
	if (!h)
	{
		port_texture_own_end(&p->own);
		p->state = 0;
		p->wait = port_pictures + 90;
		menu_sharp_busy = 0;
		return;
	}
	j->data = (unsigned char const *)(0x80000000 | h[1]);
	pitch = j->out_w * 4 + 63 & ~63;
	when = port_pictures;
	do {
		int x, y, n = menu_sharp_row(j, &x, &y, line);
		memcpy((char *)p->own.base_address + y * pitch + x * 4, line, n * 4);
	} while (!menu_sharp_done(j) && STALL_NOW() - start < MENU_SHARP_CYCLES);
	if (menu_sharp_done(j))
	{
		__asm__ volatile("sfence");
		p->state = 2;
		menu_sharp_busy = 0;
		menu_sharp_made++;
	}
}
/* as hud_sharp_find, which has looked at everything but the picture itself */
static IDirect3DBaseTexture8 *menu_sharp_find(struct bitmap_data const *b, real *to)
{
	struct menu_sharp_picture *p;
	IDirect3DBaseTexture8 *t;
	real s = PORT_OUT_H / 480.f;
	int i;

	for (i = 0; i < menu_sharp_count; i++)
		if (menu_sharp_pictures[i].source == b) break;
	p = menu_sharp_pictures + i;
	if (i == menu_sharp_count)
	{
		if (PORT_OUT_H == 480 && !strstr(tag_get_name(b->tag_index), "main_menu\\halo_logo")) return NULL;
		if (i == MENU_SHARP_PICTURES) /* a long walk through the menus: from the start, but not now, some of them are being drawn */
		{
			menu_sharp_full = 1;
			return NULL;
		}
		if (b->width < 16 || b->height < 16 || !strstr(tag_get_name(b->tag_index), "ui\\shell\\")) return NULL;
		menu_sharp_count++;
		memset(p, 0, sizeof *p);
		p->source = b;
		p->own.cache_block_index = NONE;
	}
	if (p->state == 3) return NULL;
	if (p->state < 2)
	{
		menu_sharp_work(menu_sharp_busy ? menu_sharp_busy : p);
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
