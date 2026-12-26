/* The setup before the first menu: pictures of the player's own game are drawn again for the resolutions the player wants, and kept on the hard drive. Up to now: the menu's logo (logo13.h).
   While that is needed the menu's level keeps its unused memory (20 MB: nothing is lent to sounds and textures, see scenario_tags_load), and a thread of low priority works in it.
   One file per resolution, E:\combat-optimized\logo-480.img; its first word is written last, so a file that was never finished does not count and is made again.
   The pages themselves are in settings_screens.h. */
#include "prof.h"
typedef unsigned char u8; typedef unsigned long u32;
typedef struct { unsigned short len, max; char *buf; } STR;
typedef struct { void *root; STR *name; u32 attr; } OBJ;
#define EXP __stdcall
__declspec(dllimport) long EXP NtCreateFile(void **, u32, OBJ *, void *, void *, u32, u32, u32, u32);
__declspec(dllimport) long EXP NtWriteFile(void *, void *, void *, void *, void *, void const *, u32, void *);
__declspec(dllimport) long EXP NtReadFile(void *, void *, void *, void *, void *, void *, u32, void *);
__declspec(dllimport) long EXP NtFlushBuffersFile(void *, void *);
__declspec(dllimport) long EXP NtClose(void *);
void *EXP CreateThread(void *, u32, u32 (EXP *)(void *), void *, u32, u32 *); int EXP SetThreadPriority(void *, int); int EXP CloseHandle(void *); u32 EXP GetTickCount(void);
void port_log(char const *, ...); int snprintf(char *, unsigned, char const *, ...); void *memcpy(void *, void const *, unsigned); void *memset(void *, int, unsigned);

enum { MARK = 0x33314753, VERSION = 1, SIZES = 3, LOGO_W = 640, LOGO_H = 256, PIECE = 0x10000 };
/* as the setting's numbers: 0 720 lines, 1 480, 2 540 */
static short const g_lines[SIZES] = { 720, 480, 540 };
struct head { u32 mark, version, map, w, h, pitch, bytes /* 0: this game's logo is not the usual one, keep it */, rest[121]; };
int port_setup13_holds;				/* the menu's level is loaded, its unused memory is kept for this */
int volatile port_setup13_state;		/* 0 nothing yet, 1 at work, 2 done, 3 the hard drive, 4 not enough memory */
int volatile port_setup13_done, port_setup13_size;	/* of 1000; which one is being made */
static u32 g_map, g_from, g_to; static int g_have[SIZES], g_mask;

/* ---- files */
static void *file(char const *name, int make)			/* make: 1 a file, 2 the folder */
{
	char path[96]; STR s; OBJ o; void *h; u32 io[2];
	s.len = snprintf(path, sizeof path, "\\Device\\Harddisk0\\Partition1\\combat-optimized%s", name); s.max = s.len + 1; s.buf = path; o.root = 0; o.name = &s; o.attr = 0x40;
	return NtCreateFile(&h, make == 2 ? 0x100001 : make ? 0x40100000 : 0x80100000, &o, io, 0, 0x80, 1, make == 2 ? 3 : make ? 5 : 1, make == 2 ? 0x21 : 0x60) < 0 ? 0 : h;
}
static void *logo(int size, int make) { char n[32]; snprintf(n, sizeof n, "\\logo-%d.img", g_lines[size]); return file(n, make); }
static int put(void *h, u32 at, void const *from, u32 n) { u32 io[2] = { 0, 0 }, to[2]; to[0] = at; to[1] = 0; return NtWriteFile(h, 0, 0, 0, io, from, n, to) >= 0 && io[1] == n; }
static int get(void *h, u32 at, void *to, u32 n) { u32 io[2] = { 0, 0 }, from[2]; from[0] = at; from[1] = 0; return NtReadFile(h, 0, 0, 0, io, to, n, from) >= 0 && io[1] == n; }
static int head_good(struct head const *d) { return d->mark == MARK && d->version == VERSION && d->map == g_map && (!d->bytes || (d->w <= 1024 && d->h <= 512 && d->pitch >= d->w * 4 && d->bytes == d->pitch * d->h)); }
static struct head g_head;
static int look(int size) { void *h = logo(size, 0); int ok; if (!h) return 0; ok = get(h, 0, &g_head, sizeof g_head) && head_good(&g_head); NtClose(h); return ok; }

/* ---- the menu shows it: a piece at a time. *info: width, height, pitch, bytes. 0: there is none */
void *port_setup13_open(int size, u32 *info)
{
	void *h; if (size < 0 || size >= SIZES || !g_have[size] || !(h = logo(size, 0))) return 0;
	if (!get(h, 0, &g_head, sizeof g_head) || !head_good(&g_head) || !g_head.bytes) { NtClose(h); return 0; }
	info[0] = g_head.w; info[1] = g_head.h; info[2] = g_head.pitch; info[3] = g_head.bytes; return h;
}
int port_setup13_read(void *h, u32 at, void *to, u32 n) { return get(h, sizeof(struct head) + at, to, n); }
void port_setup13_close(void *h) { NtClose(h); }

/* ---- a level is loaded: is it the menu, and is what it needs there? 1: its free memory from..to stays free */
int port_setup13_level(int menu, u32 map, u32 from, u32 to)
{
	int i; port_setup13_holds = 0; if (!menu || port_running[0] >= SIZES) return 0;
	g_map = map; for (i = 0; i < SIZES; i++) g_have[i] = look(i);
	if (g_have[port_running[0]]) return 0;
	g_from = from + 4095 & ~4095ul; g_to = to & ~4095ul; if (g_to < g_from + 18 * 1048576) { port_log("setup: only %d KB free, left out", (int)(g_to - g_from) >> 10); return 0; }
	port_log("setup: needed, %d KB free at %x", (int)(g_to - g_from) >> 10, g_from);
	port_setup13_state = port_setup13_done = 0; return port_setup13_holds = 1;
}
int port_setup13_have(int size) { return g_have[size]; }

/* ---- memory for the work: a list of pieces, neighbours joined when one is given back */
struct piece { u32 size, free, pad[2]; };
static struct piece *g_pool, *g_end;
static void pool(u32 from, u32 to) { g_pool = (struct piece *)from; g_end = (struct piece *)(to & ~15ul); g_pool->size = (u32)g_end - from; g_pool->free = 1; }
#define NEXT(p) ((struct piece *)((char *)(p) + (p)->size))
static void *pool_new(u32 n)
{
	struct piece *p, *q; n = (n + 15 & ~15ul) + sizeof *p;
	for (p = g_pool; p < g_end; p = NEXT(p)) if (p->free)
	{
		while ((q = NEXT(p)) < g_end && q->free) p->size += q->size;
		if (p->size < n) continue;
		if (p->size >= n + 64) { q = (struct piece *)((char *)p + n); q->size = p->size - n; q->free = 1; p->size = n; }
		p->free = 0; return p + 1;
	}
	return 0;
}
static void pool_free(void *a) { ((struct piece *)a - 1)->free = 1; }

/* ---- the work */
static int g_before, g_share, g_all, g_tiles, g_tile;		/* in what the sizes cost, see g_cost */
static int const g_cost[SIZES] = { 74, 49, 54 };
static void step(int done, int all) { g_tiles = all; g_tile = done; port_setup13_done = (int)((g_before + (float)g_share * done / all) * 1000.f / g_all); }
static void part(int tenths) { if (g_tiles) port_setup13_done = (int)((g_before + (float)g_share * (g_tile + tenths * .1f) / g_tiles) * 1000.f / g_all); }
#define L13_ALLOC(n) pool_new(n)
#define L13_FREE(p) pool_free(p)
#define L13_STEP(done, all) step(done, all)
#define L13_PART(tenths) part(tenths)
#include "logo13.h"
static void unpack(u8 const *b, int blocks, int w, int h, u8 *to)		/* DXT5, blocks: in a row of the picture; to: R G B A */
{
	int x, y, i, c;
	for (y = 0; y < h; y += 4) for (x = 0; x < w; x += 4)
	{
		u8 const *q = b + (y / 4 * blocks + x / 4) * 16; int a[8], p[4][3], c0 = q[8] | q[9] << 8, c1 = q[10] | q[11] << 8;
		a[0] = q[0]; a[1] = q[1]; for (i = 2; i < 8; i++) a[i] = a[0] > a[1] ? ((8 - i) * a[0] + (i - 1) * a[1]) / 7 : i == 6 ? 0 : i == 7 ? 255 : ((6 - i) * a[0] + (i - 1) * a[1]) / 5;
		for (i = 0; i < 2; i++) { int v = i ? c1 : c0, r = v >> 11, g = v >> 5 & 63, l = v & 31; p[i][0] = r << 3 | r >> 2; p[i][1] = g << 2 | g >> 4; p[i][2] = l << 3 | l >> 2; }
		for (c = 0; c < 3; c++) { p[2][c] = (2 * p[0][c] + p[1][c]) / 3; p[3][c] = (p[0][c] + 2 * p[1][c]) / 3; }
		for (i = 0; i < 16; i++)
		{
			u8 *d = to + ((y + (i >> 2)) * w + x + (i & 3)) * 4; int k = q[12 + (i >> 2)] >> (i & 3) * 2 & 3, half = i >> 3; u32 n = q[2 + half * 3] | q[3 + half * 3] << 8 | q[4 + half * 3] << 16;
			d[0] = p[k][0]; d[1] = p[k][1]; d[2] = p[k][2]; d[3] = a[n >> (i & 7) * 3 & 7];
		}
	}
}
static u8 g_first[4];
static int save(int size, u8 *picture)
{
	u32 at; int ok; void *h = file("", 2); if (h) NtClose(h);
	if (!(h = logo(size, 1))) return 0;
	g_head.mark = 0; ok = put(h, 0, &g_head, sizeof g_head);
	for (at = 0; ok && at < g_head.bytes; at += PIECE) ok = put(h, sizeof g_head + at, picture + at, g_head.bytes - at < PIECE ? g_head.bytes - at : PIECE);
	if (ok) { u32 io[2]; ok = NtFlushBuffersFile(h, io) >= 0; g_head.mark = MARK; ok = ok && put(h, 0, &g_head, sizeof g_head); NtFlushBuffersFile(h, io); }
	NtClose(h); if (ok) g_have[size] = 1; return ok;
}
static u32 EXP work(void *nothing)
{
	int size, i, m = 0x9f80, was = 0, state = 2; u8 *dxt = (u8 *)g_from, *src, *out; u32 room = g_from + LOGO_W * LOGO_H, start = GetTickCount();
	__asm__ volatile("ldmxcsr %0" : : "m"(m));		/* numbers next to nothing are nothing: they cost 100 times as much */
	for (g_before = size = 0; size < SIZES; size++, was = 0) if (g_mask >> size & 1)
	{
		float s = g_lines[size] / 480.f; int w = (int)(LOGO_W * s + .5f), h = (int)(LOGO_H * s + .5f), pitch = w * 4 + 63 & ~63; u32 t = GetTickCount();
		port_setup13_size = size; g_share = g_cost[size]; g_tiles = 0; memset(&g_head, 0, sizeof g_head); g_head.version = VERSION; g_head.map = g_map;
		if (g_first[0])					/* 0: not the usual picture, only the note that there is nothing to do */
		{
			pool(room, g_to); l13_failed = 0; src = pool_new(LOGO_W * LOGO_H * 4); out = pool_new(pitch * h); if (!src || !out) { state = 4; break; }
			unpack(dxt, LOGO_W / 4, LOGO_W, LOGO_H, src);
			if (!logo13(src, LOGO_W, LOGO_H, out, pitch, s)) { state = 4; break; }
			for (i = 0; i < pitch * h; i += 4) { u8 r = out[i]; out[i] = out[i + 2]; out[i + 2] = r; }
			g_head.w = w; g_head.h = h; g_head.pitch = pitch; g_head.bytes = pitch * h;
		}
		else out = 0;
		if (!save(size, out)) { state = 3; break; }
		g_before += g_share; port_log("setup: logo for %d lines, %d x %d, %u ms, %d outlines", g_lines[size], w, h, GetTickCount() - t, l13_lines);
	}
	if (state == 2) port_setup13_done = 1000;
	port_log("setup: over, %u ms, state %d", GetTickCount() - start, state); port_setup13_state = state; return 0;
}
/* mask: a bit per size. dxt: the logo as the graphics chip has it, 1024 x 256 DXT5; 0: it is something else */
void port_setup13_start(int mask, u8 const *dxt)
{
	void *h; int i; if (port_setup13_state == 1) return;
	for (g_mask = g_all = i = 0; i < SIZES; i++) if (mask >> i & 1 && !g_have[i]) { g_mask |= 1 << i; g_all += g_cost[i]; }
	if (!g_all || !port_setup13_holds) { port_setup13_state = 2; return; }
	g_first[0] = dxt != 0; if (dxt) for (i = 0; i < LOGO_H / 4; i++) memcpy((u8 *)g_from + i * LOGO_W * 4, dxt + i * 4096, LOGO_W * 4);
	port_setup13_done = 0; port_setup13_state = 1;
	if (!(h = CreateThread(0, 65536, work, 0, 0, 0))) { port_setup13_state = 4; return; }
	SetThreadPriority(h, -1); CloseHandle(h);
}
