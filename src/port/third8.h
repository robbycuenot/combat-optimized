/* screen8: a third screen buffer beside Direct3D's own two, for the modes that start with two (720 and 1080 lines). Included by hd.h.
   Direct3D takes all its screen buffers in ONE gap-free run and fails if there is none; but nothing ties them together: each has its own address in the device, and a tiled area of its own will do.
   So the third one can lie anywhere (a multiple of 16 KB), come after the start and go away again.
	O_third8   0 as before. Otherwise the most pages of 16 KB the texture cache may give up for it, read once at the start: 48 is enough for 4:3 DIRECT at 720 lines, 225 for everything at 720 lines.
	           It takes exactly what is missing after the memory a smaller mode leaves over, so all others find as much free memory as with two buffers. If that is more than allowed, or there is no run: two buffers.
   port_third8_give / port_third8_back: the same with memory of somebody else's (a run freed behind the tags), while the game runs. Only from the thread that draws, never inside a picture. */
static struct { char *memory; unsigned long size; int on, own, tried; } port_third8;
int port_third8_corners;		/* bytes saved elsewhere, see rasterizer_xbox_draw_primitives.c */
#define THIRD8_ROUND(v) ((v) + 0x3fff & ~0x3ffful)
#define THIRD8_COLOR(w) THIRD8_ROUND((PORT_COLOR16 ? 4096ul : PORT_TILE_PITCH(w)) * PORT_BUFFER_H)
#define THIRD8_COLOR1080 THIRD8_ROUND(4096ul * 1080)
static unsigned long third8_size(int w) { return PORT_1080 ? THIRD8_COLOR1080 : THIRD8_COLOR(w); }

/* called before the texture cache is made: how many pages of 16 KB it has to do without */
int port_third8_reserve(void)
{
	int wide = PORT_1080 ? 1920 : 1280; long need, pages;
	if (!port_opt[O_third8] || port_narrow || PORT_TRUE1080 || !port_native || port_queue || PORT_OUT_H < 720 || port_third8.memory) return 0;
	need = port_third8.size = third8_size(PORT_SCREEN_W);
	need -= 2 * (third8_size(wide) - third8_size(PORT_SCREEN_W));                                          /* what this mode takes less than the 16:9 one, for which the texture cache was measured */
	need -= (PORT_TILE_PITCH(wide) - PORT_DEPTH_PITCH) * PORT_BUFFER_H;
	if (port_opt[O_corners8]) need -= port_third8_corners = 24 * 8192;
	if (port_opt[O_lend8] >= 512 && port_opt[O_lend8] <= 2048 && !PORT_1080) need -= PORT_SOUND_CACHE - port_opt[O_lend8] * 1024;      /* the sound cache moves into level memory: lend8.h */
	if ((port_opt[O_state8] & 3) == 3) need -= 424 * 1024;                                                 /* state8.h */
	pages = need > 0 ? need + 0x3fff >> 14 : 0;
	if (pages > port_opt[O_third8]) { port_log("third screen buffer: %d pages missing, %d allowed: two buffers", pages, port_opt[O_third8]); return 0; }
	port_third8.memory = MmAllocateContiguousMemoryEx(port_third8.size, 0, 0x3ffb000, 0x4000, 0x404);
	if (!port_third8.memory) { port_log("third screen buffer: no run of %u KB: two buffers", port_third8.size >> 10); return 0; }
	port_third8.own = 1;
	port_log("third screen buffer: %u KB at %p, %d pages less for textures", port_third8.size >> 10, port_third8.memory, pages);
	return pages;
}
/* nothing under way: the chip has done everything and every finished picture has been on the screen. Direct3D's lists: [0] the buffer drawn next, [1] the one on the screen, [2] the third */
static unsigned long *third8_quiet(void)
{
	unsigned long *d = *(unsigned long **)0x192390; int i;
	port_BlockUntilIdle();
	for (i = 0; i < 8 && ((int (__fastcall *)(void *))0x18a1a0)((char *)d + 0x2308); i++) ((void (__stdcall *)(void))0x181170)();      /* CMiniport::IsFlipPending, BlockUntilVerticalBlank */
	return i < 8 ? d : 0;
}
static void third8_count(unsigned long *d, int n)
{
	unsigned long *p;
	d[0x214c / 4] = n;
	p = ((unsigned long *(__stdcall *)(void *))0x188660)(d); *p++ = 0xc0120; *p++ = 0; *p++ = 1; *p++ = n; *d = (unsigned long)p;      /* shown, drawn, how many: as when Direct3D starts */
	port_BlockUntilIdle();
	port_queue = n - 2;
}
static int third8_on(void)
{
	struct port_tile t = { 0, port_third8.memory, port_third8.size, 0, 0, 0 }; unsigned long *d, *s;
	if (port_third8.on || !port_third8.memory || !(d = third8_quiet()) || d[0x214c / 4] != 2) return 0;
	s = d + 0x2150 / 4;                                                                                    /* 6 words each: Common, Data, Lock, Format, Size, Parent */
	t.pitch = ((unsigned long (__stdcall *)(void *))0x1811e0)(s);
	if (t.pitch * (PORT_1080 ? 1080 : PORT_BUFFER_H) > t.size) { port_log("third screen buffer: too small"); return 0; }
	memset(port_third8.memory, 0, port_third8.size);
	if (PORT_SCREEN_W != 1920) { port_SetTile(2, &t); port_tiles[2] = t; }                                 /* Direct3D leaves 1920 without tiles */
	s[12] = 0x1050001; s[13] = (unsigned long)port_third8.memory & 0x3ffffff; s[14] = 0; s[15] = s[3]; s[16] = s[4]; s[17] = 0;
	third8_count(d, 3); port_third8.on = 1; port_bars = 8;
	port_log("three screen buffers: %08X %08X %08X", s[1], s[7], s[13]);
	return 1;
}
/* 1: gone (or never there), its memory is free; 0: it is the picture on the screen, ask again after the next one */
static int third8_off(void)
{
	unsigned long *d, *s, a = (unsigned long)port_third8.memory & 0x3ffffff, k;
	if (!port_third8.on) return 1;
	if (!(d = third8_quiet())) return 0;
	s = d + 0x2150 / 4;
	if (s[7] == a) return 0;
	if (s[1] == a) { s[1] = s[13]; s[13] = a; k = s[2]; s[2] = s[14]; s[14] = k; }
	third8_count(d, 2); port_third8.on = 0;
	if (port_tiles[2].memory) { port_SetTile(2, 0); memset(&port_tiles[2], 0, sizeof port_tiles[2]); }
	return 1;
}
unsigned long port_third8_size(void) { return port_native && PORT_OUT_H >= 720 ? third8_size(PORT_SCREEN_W) : 0; }      /* what give needs, at a multiple of 16 KB */
/* 1: taken, in use from the next picture on. The caller must not touch it until port_third8_back has said 1 */
int port_third8_give(void *run, unsigned long size)
{
	if (port_third8.memory || !port_native || PORT_OUT_H < 720 || size < third8_size(PORT_SCREEN_W) || (unsigned long)run & 0x3fff) return 0;
	port_third8.memory = run; port_third8.size = third8_size(PORT_SCREEN_W); port_third8.own = port_third8.tried = 0;
	return 1;
}
/* between two pictures; when it says 0, draw one more picture and ask again */
int port_third8_back(void)
{
	if (!port_third8.memory) return 1;
	if (port_third8.own || !third8_off()) return 0;
	port_third8.memory = 0;
	return 1;
}
static void port_third8_after_present(void)
{
	if (!port_third8.memory || port_third8.on || port_third8.tried) return;
	port_third8.tried = 1;
	if (!third8_on()) port_log("third screen buffer: not taken, two buffers");
}
