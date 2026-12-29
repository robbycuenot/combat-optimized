/* The counter of pictures per second, drawn like the game's own displays: a slanted blue plate beside the ammunition's, with the same kind of
   digits. Made here from straight strokes at the size of the screen's dots, so nothing is stretched; after that a picture costs one draw of
   three rectangles. Included by output.h. The loading screen makes each picture from the one on the screen, counter and all. So while a
   level loads, what lies under the counter is kept first (port_count_keep) and the loading screen takes that corner from there
   (port_count_under) */
void __stdcall port_CopyRects(IDirect3DSurface8 const *, struct tagRECT const *, unsigned, IDirect3DSurface8 *, long const *) __asm__(
	"_D3DDevice_CopyRects@20");
static struct {
	IDirect3DBaseTexture8 sheet, under;
	IDirect3DSurface8 keep;
	int made, x, y, w, h, dw, dh, dx, dy, step, mx, my, uw, uh, kept;
} port_count;
extern int port_pictures;
int port_counter_away = -9; /* the last picture in which the settings lay where the counter is (port/menu/settings_panel.h) */
#define PORT_COUNTER_AWAY (port_pictures - port_counter_away < 3)
int port_loading_now;
#define COUNT_SLANT .36f
#ifndef PORT_PLAYER
unsigned port_load_time[16][8]; /* the loading screen, for tests: clock at the start, before and after its wait, before and after the
                                   game's, after Present, at the end; refreshes */
void port_load_note(int i) { port_load_time[port_pictures & 15][i] = processor_clock(); }
/* clocks: all that follows a finished picture, the counter alone; pictures; counters */
__attribute__((used)) volatile unsigned port_count_cost[4];
#endif

static float port_count_edge(float d) /* d dots inside */
{
	d += .5f;
	return d < 0.f ? 0.f : d > 1.f ? 1.f : d;
}
/* how much of a dot the strokes of a character cover: bits a b c d e f g, clockwise from the top and the middle one last */
static float port_count_ink(int strokes, float x, float y, float w, float h, float half, float sx, float sy)
{
	static unsigned char const at[7][4] = { { 0, 0, 2, 0 }, { 2, 0, 2, 1 }, { 2, 1, 2, 2 }, { 0, 2, 2, 2 }, { 0, 1, 0, 2 }, { 0, 0, 0, 1 },
		{ 0, 1, 2, 1 } }; /* in half widths and half heights */
	float most = 0.f;
	int i;
	for (i = 0; i < 7; i++)
		if (strokes >> i & 1)
		{
			float x0 = at[i][0] * w * .5f - half, y0 = at[i][1] * h * .5f - half, x1 = at[i][2] * w * .5f + half,
				  y1 = at[i][3] * h * .5f + half;
			float c = port_count_edge((x - x0 < x1 - x ? x - x0 : x1 - x) * sx) * port_count_edge((y - y0 < y1 - y ? y - y0 : y1 - y) * sy);
			if (c > most) most = c;
		}
	return most;
}
static void port_count_texture(IDirect3DBaseTexture8 *t, void *m, int w, int h, int pitch, unsigned long format)
{
	memset(t, 0, sizeof *t);
	t->Common = D3DCOMMON_TYPE_TEXTURE | 0x100;
	t->Data = PHYSICAL(m);
	t->Format = (RASTERIZER_TARGET_RENDER_PRIMARY_FORMAT & ~0xff00ul) | format << 8;
	t->Size = (w - 1) | (h - 1) << 12 | (unsigned long)(pitch / 64 - 1) << 24;
}
static int port_count_make(void)
{
	static unsigned char const digit[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f }, word[3] = { 0x71, 0x73, 0x6d };
	int const out = port_narrow ? PORT_SCREEN_W - 2 * port_narrow_side : PORT_OUT_W;
	float const sy = PORT_OUT_H / 480.f, sx = out / (640.f * port_wide), W = 51.f, H = 16.f; /* the plate, in lines of a picture of 480 */
	int sw, sh, pitch, up, i, x, y, k;
	unsigned long *m;

	port_count.made = -1;
	port_count.mx = (int)(5.f * out / 640.f) + 3;
	port_count.my = (int)(3.f * sy) + 2; /* the loading screen moves everything outwards, at the left edge up to 5.5 dots of a picture 640
	                                        wide, however wide the screen is: that far around the counter is taken from below it too */
	port_count.x = (int)(67.f * sx) + (port_narrow && !port_one_screen ? port_narrow_side : 0);
	port_count.y = (int)(15.f * sy);
	port_count.w = (int)((W + H * COUNT_SLANT) * sx) + 3;
	port_count.h = (int)(H * sy) + 2;
	port_count.dw = (int)((7.4f + 10.6f * COUNT_SLANT) * sx) + 3;
	port_count.dh = (int)(10.6f * sy) + 2;
	port_count.dx = (int)(7.3f * sx + .5f);
	port_count.dy = (int)(2.7f * sy + .5f);
	port_count.step = (int)(9.f * sx + .5f);
	sw = 5 * port_count.dw > port_count.w ? 5 * port_count.dw : port_count.w;
	sh = port_count.h + 2 * port_count.dh;
	pitch = (sw * 4 + 63) & ~63;
	port_count.uw = port_count.w + 2 * port_count.mx + 2;
	port_count.uh = port_count.h + 2 * port_count.my + 2;
	up = (port_count.uw * 4 + 63) & ~63;
	m = CHIP_MEMORY(pitch * sh + 63 + up * port_count.uh, 0x1000);
	if (!m) return 0;
	for (y = 0; y < sh; y++)
		for (x = 0; x < pitch / 4; x++)
		{
			unsigned long dot = 0;
			if (y < port_count.h && x < port_count.w)
			{
				float v = (y + .5f) / sy, u = (x + .5f) / sx - (H - v) * COUNT_SLANT - .5f, ax = fabsf(u - W * .5f) - W * .5f + 2.f,
					  ay = fabsf(v - H * .5f) - H * .5f + 2.f, d, in, rim, ink = 0.f, a, b[3];
				/* the light the ammunition's plate adds, measured over sky and rock; 36% of what is behind it shows through */
				static float const top[3] = { 30.f, 114.f, 199.f }, low[3] = { 36.f, 105.f, 176.f }, line[3] = { 160.f, 205.f, 245.f },
								   word_color[3] = { 212.f, 236.f, 255.f };
				d = (ax > 0.f && ay > 0.f ? 2.f - sqrtf(ax * ax + ay * ay) : 2.f - (ax > ay ? ax : ay)) *
					sy; /* dots inside the rounded plate */
				in = port_count_edge(d);
				rim = in - port_count_edge(d - 1.1f * sy);
				for (k = 0; k < 3; k++)
				{
					float c = port_count_ink(word[k], u - 27.6f - 6.2f * k, v - 6.6f, 3.6f, 5.6f, .55f, sx, sy);
					if (c > ink) ink = c;
				}
				for (k = 0; k < 3; k++)
				{
					b[k] = top[k] + (low[k] - top[k]) * v / H;
					b[k] += (line[k] - b[k]) * rim;
					b[k] = (b[k] + (word_color[k] - b[k]) * ink) * in + .5f;
				}
				a = .64f + .36f * (rim > ink ? rim : ink);
				a *= in;
				dot = (unsigned long)(a * 255.f + .5f) << 24 | (unsigned long)b[0] << 16 | (unsigned long)b[1] << 8 | (unsigned long)b[2];
			}
			else if (y >= port_count.h && x < 5 * port_count.dw)
			{
				i = (y - port_count.h) / port_count.dh * 5 + x / port_count.dw;
				{
					float v = ((y - port_count.h) % port_count.dh + .5f) / sy,
						  u = (x % port_count.dw + .5f) / sx - (10.6f - v) * COUNT_SLANT - .5f;
					float c = port_count_ink(digit[i], u - .8f, v - .8f, 5.6f, 9.f, .8f, sx, sy);
					dot = (unsigned long)(c * 255.f + .5f) << 24 | (unsigned long)(c * 212.f + .5f) << 16 |
						(unsigned long)(c * 236.f + .5f) << 8 | (unsigned long)(c * 255.f + .5f);
				}
			}
			m[y * pitch / 4 + x] = dot;
		}
	port_count_texture(&port_count.sheet, m, sw, sh, pitch, D3DFMT_LIN_A8R8G8B8);
	m = (unsigned long *)(((unsigned long)m + pitch * sh + 63) & ~63ul);
	port_count_texture(&port_count.under, m, port_count.uw, port_count.uh, up, D3DFMT_LIN_A8R8G8B8);
	port_count.keep.Common = 0x1050000 | 0x100;
	port_count.keep.Data = port_count.under.Data;
	port_count.keep.Format = port_count.under.Format;
	port_count.keep.Size = port_count.under.Size;
	return port_count.made = 1;
}
static unsigned long port_count_words[48]; /* the twelve corners as the chip gets them: place on the sheet, place on the screen (what
                                              IDirect3DDevice8_SetVertexData2s writes) */
static unsigned long *port_count_part(unsigned long *p, int x, int y, int u, int v, int w, int h)
{
	int i;
	for (i = 0; i < 4; i++)
	{
		int right = i == 1 || i == 2 ? w : 0, low = i >= 2 ? h : 0;
		*p++ = CHIP_COMMAND(CHIP_VERTEX_2S + 4 * D3DVSDE_SPECULAR, 1);
		*p++ = (unsigned long)(v + low) << 16 | (u + right);
		*p++ = CHIP_COMMAND(CHIP_VERTEX_2S, 1);
		*p++ = (unsigned long)(y + low) << 16 | (x + right);
	}
	return p;
}
/* what the counter will cover, for the next picture of the loading screen. The screen must be the target */
static void port_count_keep(IDirect3DSurface8 *screen)
{
	struct tagRECT r = { port_count.x - port_count.mx, port_count.y - port_count.my, port_count.x - port_count.mx + port_count.uw,
		port_count.y - port_count.my + port_count.uh };
	long p[2] = { 0, 0 };
	if ((screen->Format & 0xff00) != (port_count.keep.Format & 0xff00)) return; /* 16-bit pictures of the 1080-line tests */
	port_CopyRects(screen, &r, 1, &port_count.keep, p);
	port_count.kept = port_pictures + 1;
}
/* for the loading screen, once it has drawn the picture before: the place to draw again, what from, and where that begins. 0: there is no
   counter */
int port_count_under(IDirect3DBaseTexture8 **from, D3DRECT *place, int *x, int *y)
{
	port_loading_now = 1;
	if (port_opt[O_frame_counter] < 1 || port_count.made < 1 || PORT_COUNTER_AWAY) return 0;
	place->x1 = port_count.x - port_count.mx;
	place->y1 = port_count.y - port_count.my;
	place->x2 = port_count.x + port_count.w;
	place->y2 = port_count.y + port_count.h;
	if (port_count.kept == port_pictures)
	{
		*from = &port_count.under;
		*x = place->x1;
		*y = place->y1;
	}
	else
	{ /* the first one still has the menu's or the level's below it, counter and all: what stands right of it will do for one picture */
		*from = NULL;
		*x = -port_count.uw;
		*y = 0;
	}
	return 1;
}
static void port_count_draw(int n)
{
	static int shown = -1;
	unsigned long *d, *p;
	int i;
	if (n > 99) n = 99;
	if (n != shown)
	{
		int const x = port_count.x + port_count.dx, y = port_count.y + port_count.dy, w = port_count.dw, h = port_count.dh, ten = n / 10,
				  one = n % 10;
		shown = n;
		p = port_count_part(port_count_words, port_count.x, port_count.y, 0, 0, port_count.w, port_count.h);
		p = port_count_part(p, x, y, ten % 5 * w, port_count.h + ten / 5 * h, ten ? w : 0, ten ? h : 0);
		port_count_part(p, x + port_count.step, y, one % 5 * w, port_count.h + one / 5 * h, w, h);
	}
	IDirect3DDevice8_SetTexture(global_d3d_device, 0, &port_count.sheet);
	SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
	SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST);
	d = D3D_DEVICE;
	p = D3D_START_PUSH(d);
	for (i = 0; i < 48; i++) p[i] = port_count_words[i];
	*d = (unsigned long)(p + 48);
	IDirect3DDevice8_End(global_d3d_device);
}
