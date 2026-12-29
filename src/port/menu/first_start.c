/* The setup before the first menu: pictures of the player's own game are drawn again for the resolutions the player wants, and kept on the
   hard drive: the menu's logo (logo_shapes.h) and, when wanted, the intro film (film_make.c). While that is needed the menu's level keeps
   its unused memory (20 MB: nothing is lent to sounds and textures, see scenario_tags_load), and a thread of low priority works in it. One
   file per resolution, E:\combat-optimized\logo-480.img; its first word is written last, so a file that was never finished does not count
   and is made again. The pages themselves are in settings_screens.h. */
#include "port/system/port.h"
#include "port/system/library.h"
#include "port/system/kernel.h"
#include "port/film/film_format.h"
typedef unsigned char u8;
typedef unsigned long u32;
#define EXP __stdcall
struct section {
	u32 flags, address, size, file, file_size;
	char const *name;
	long wanted;
	unsigned short *head, *tail;
	u8 digest[20];
};
__declspec(dllimport) long EXP XeLoadSection(struct section *);
__declspec(dllimport) long EXP XeUnloadSection(struct section *);
void *texture_cache_steal_memory(long size);
void texture_cache_return_memory(void);
int port_idle_memory_films(int on);
void port_bink_memory(void);
void *EXP CreateThread(void *, u32, u32(EXP *)(void *), void *, u32, u32 *);
int EXP SetThreadPriority(void *, int);
int EXP CloseHandle(void *);
u32 EXP GetTickCount(void);
void port_settings_save(void);
int film_build(struct film_job *);
void port_log(char const *, ...);
int snprintf(char *, unsigned, char const *, ...);
void *memcpy(void *, void const *, unsigned);
void *memset(void *, int, unsigned);

enum { MARK = 0x33314753, VERSION = 1, SIZES = 3, LOGO_W = 640, LOGO_H = 256, PIECE = 0x10000 };
/* as the setting's numbers: 0 720 lines, 1 480, 2 540 */
static short const g_lines[SIZES] = { 720, 480, 540 };
struct head {
	u32 mark, version, map, w, h, pitch, bytes /* 0: this game's logo is not the usual one, keep it */, rest[121];
};
int port_first_start_holds; /* the menu's level is loaded, its unused memory is kept for this */
int volatile port_first_start_state; /* 0 nothing yet, 1 at work, 2 done, 3 the hard drive, 4 not enough memory */
int volatile port_first_start_done, port_first_start_size; /* of 1000; which one is being made */
static u32 g_map, g_from, g_to;
static int g_have[SIZES], g_mask;

/* ---- files */
enum {
	FILE_READ,
	FILE_NEW,
	FILE_FOLDER,
	FILE_GO_ON, /* there already, for writing */
	FILE_READ_PAST_CACHE
};
static void *file(char const *name, int make)
{
	char path[96];
	struct kernel_string s;
	struct kernel_object o;
	void *h;
	u32 io[2];
	s.length = snprintf(path, sizeof path, "\\Device\\Harddisk0\\Partition1\\combat-optimized%s", name);
	s.room = s.length + 1;
	s.text = path;
	o.root = 0;
	o.name = &s;
	o.attributes = 0x40;
	return NtCreateFile(&h,
			   make == FILE_FOLDER                          ? KERNEL_FOLDER_ACCESS
				   : make == FILE_NEW || make == FILE_GO_ON ? KERNEL_WRITE
															: KERNEL_READ,
			   &o, io, 0, KERNEL_NORMAL, KERNEL_SHARE_READ,
			   make == FILE_FOLDER    ? KERNEL_OPEN_OR_MAKE
				   : make == FILE_NEW ? KERNEL_MAKE_NEW
									  : KERNEL_OPEN,
			   make == FILE_FOLDER                ? KERNEL_WAIT | KERNEL_FOLDER
				   : make == FILE_READ_PAST_CACHE ? KERNEL_WAIT | KERNEL_FILE | KERNEL_PAST_CACHE
												  : KERNEL_WAIT | KERNEL_FILE) < 0
		? 0
		: h;
}
static void *logo(int size, int make)
{
	char n[32];
	snprintf(n, sizeof n, "\\logo-%d.img", g_lines[size]);
	return file(n, make);
}
static void size_to(void *h, u32 n)
{
	u32 io[2], to[2];
	to[0] = n;
	to[1] = 0;
	NtSetInformationFile(h, io, to, 8, KERNEL_SET_SIZE);
}
static int put(void *h, u32 at, void const *from, u32 n)
{
	u32 io[2] = { 0, 0 }, to[2];
	to[0] = at;
	to[1] = 0;
	return NtWriteFile(h, 0, 0, 0, io, from, n, to) >= 0 && io[1] == n;
}
static int get(void *h, u32 at, void *to, u32 n)
{
	u32 io[2] = { 0, 0 }, from[2];
	from[0] = at;
	from[1] = 0;
	return NtReadFile(h, 0, 0, 0, io, to, n, from) >= 0 && io[1] == n;
}
static int head_good(struct head const *d)
{
	return d->mark == MARK && d->version == VERSION && d->map == g_map &&
		(!d->bytes || (d->w <= 1024 && d->h <= 512 && d->pitch >= d->w * 4 && d->bytes == d->pitch * d->h));
}
static struct head g_head;
static int look(int size)
{
	void *h = logo(size, FILE_READ);
	int ok;
	if (!h) return 0;
	ok = get(h, 0, &g_head, sizeof g_head) && head_good(&g_head);
	NtClose(h);
	return ok;
}

/* ---- the menu shows it: a piece at a time. *info: width, height, pitch, bytes. 0: there is none */
void *port_first_start_open(int size, u32 *info)
{
	void *h;
	if (size < 0 || size >= SIZES || !g_have[size] || !(h = logo(size, FILE_READ))) return 0;
	if (!get(h, 0, &g_head, sizeof g_head) || !head_good(&g_head) || !g_head.bytes)
	{
		NtClose(h);
		return 0;
	}
	info[0] = g_head.w;
	info[1] = g_head.h;
	info[2] = g_head.pitch;
	info[3] = g_head.bytes;
	return h;
}
int port_first_start_read(void *h, u32 at, void *to, u32 n) { return get(h, sizeof(struct head) + at, to, n); }
void port_first_start_close(void *h) { NtClose(h); }

/* ---- the intro film. */
int port_first_start_film /* being made */;
static struct film_job g_job;
static int g_film /* the film has to be made */, g_direct;
static void *g_film_file, *g_lent;
static u32 g_film_start;
static int g_film_first;
#define FILM_NAME "\\intro.film"
enum { FILM_RESERVED = 200000000 }; /* bytes, more than it needs */
/* 0 nothing of use, 1 a part of the film's own pictures, 2 all of those: 30 per second, 3 everything */
static int film_head(struct film_file_head *d)
{
	void *h = file(FILM_NAME, FILE_READ);
	int ok;
	if (!h) return 0;
	ok = get(h, 0, d, sizeof *d);
	NtClose(h);
	return !ok || d->mark != FILM_MARK || d->version != FILM_VERSION || d->film != FILM_FILM ? 0
		: d->done[0] != FILM_PICTURES                                                        ? 1
		: d->done[1] != FILM_PICTURES                                                        ? 2
																							 : 3;
}
int port_film_there(void)
{
	struct film_file_head d;
	return film_head(&d) >= 2;
}
int port_film_needs(int again) /* again: the player has just asked for it */
{
	struct film_file_head d;
	int k = film_head(&d);
	return k < 2 || (k == 2 && (again || !d.enough));
}
void port_film_again(void)
{
	struct film_file_head d;
	void *h;
	if (film_head(&d) == 2 && d.enough && (h = file(FILM_NAME, FILE_GO_ON)))
	{
		d.enough = 0;
		put(h, 0, &d, sizeof d);
		NtClose(h);
	}
}
void *port_film_open(struct film_file_head *d) { return port_set[S_film] && film_head(d) >= 2 ? file(FILM_NAME, FILE_READ_PAST_CACHE) : 0; }
int port_film_read(void *h, u32 at, void *to, u32 n) /* the last piece is short */
{
	u32 io[2] = { 0, 0 }, from[2];
	from[0] = at;
	from[1] = 0;
	return NtReadFile(h, 0, 0, 0, io, to, n, from) >= 0;
}
void port_film_close(void *h) { NtClose(h); }
static int film_put(unsigned at, void const *from, unsigned n) { return put(g_film_file, at, from, n); }
static int film_save(void)
{
	u32 io[2];
	return NtFlushBuffersFile(g_film_file, io) >= 0 && put(g_film_file, 0, &g_job.head, sizeof g_job.head) &&
		NtFlushBuffersFile(g_film_file, io) >= 0;
}
static struct section *section(char const *name)
{
	struct section *s = *(struct section **)XBE_SECTIONS;
	int i, k, n = XBE_SECTION_COUNT;
	for (i = 0; i < n; i++)
	{ /* the first whose name starts so; those of the film's code follow each other */
		for (k = 0; name[k] && s[i].name[k] == name[k]; k++);
		if (!name[k]) return s + i;
	}
	return 0;
}
/* the program's sections whose names begin so: into memory or out of it */
int port_sections(char const *start, int on)
{
	struct section *s = section(start);
	int ok = s != 0;
	for (; s && s->name[0] == start[0] && s->name[1] == start[1] && s->name[2] == start[2]; s++)
		if (on ? XeLoadSection(s) < 0 : s->wanted > 0 && XeUnloadSection(s) < 0)
		{
			port_log("!setup: section %s: failed", s->name);
			ok = 0;
		}
	return ok;
}
int port_film_table(void *to, u32 room) /* straight from the xbe */
{
	struct section *s = section("FILMTAB");
	struct kernel_object o;
	void *h;
	u32 io[2];
	int ok;
	if (!s || s->file_size > room) return 0;
	o.root = 0;
	o.name = XeImageFileName;
	o.attributes = 0x40;
	if (NtCreateFile(&h, KERNEL_READ, &o, io, 0, KERNEL_NORMAL, KERNEL_SHARE_READ, KERNEL_OPEN, KERNEL_WAIT | KERNEL_FILE) < 0) return 0;
	ok = get(h, s->file, to, s->file_size);
	NtClose(h);
	return ok;
}
static int film_known(void) /* is it the intro.bik the table was made for? Every byte counts */
{
	static char const name[] = "\\??\\D:\\bink\\intro.bik";
	struct kernel_string s;
	struct kernel_object o;
	void *h;
	u32 io[2], at, i, n, sum = 2166136261u, *b = (u32 *)g_from;
	int ok = 1;
	kernel_name(&o, &s, (char *)name, sizeof name - 1);
	if (NtCreateFile(&h, KERNEL_READ, &o, io, 0, KERNEL_NORMAL, KERNEL_SHARE_READ, KERNEL_OPEN, KERNEL_WAIT | KERNEL_FILE) < 0) return 0;
	for (at = 0; ok && at < FILM_FILM; at += n)
	{
		n = FILM_FILM - at < 0x40000 ? FILM_FILM - at : 0x40000;
		ok = get(h, at, b, n);
		for (i = 0; i < n / 4; i++) sum = (sum ^ b[i]) * 16777619u;
	}
	if (ok && get(h, at, b, 1)) ok = 0;
	NtClose(h);
	port_log("setup: intro.bik %08X%s", sum, ok ? "" : ", another size");
	return ok && sum == FILM_SUM;
}
/* by what the pictures cost: the first quarter of the film hardly moves, and one between costs twice as much as one of the film's own */
static int film_cost(int track, int i)
{
	static short const at[] = { 0, 96, 144, 192, 240, 288, 336, 384, 432, 481 }, cost[] = { 0, 33, 71, 183, 361, 558, 704, 819, 911, 1000 };
	int k = 0, v;
	while (k < 8 && i >= at[k + 1]) k++;
	v = cost[k] + (cost[k + 1] - cost[k]) * (i - at[k]) / (at[k + 1] - at[k]);
	return track ? 330 + v * 670 / 1000 : v * 330 / 1000;
}
static int film(void) /* the state to end with */
{
	void *h;
	int r = FILM_OK;
	u32 t = GetTickCount();
	struct film_file_head *d = &g_job.head;
	if (!film_known()) return 5;
	h = file("", FILE_FOLDER);
	if (h) NtClose(h);
	if (film_head(d) && (g_film_file = file(FILM_NAME, FILE_GO_ON)))
		port_log("setup: the film goes on from picture %u + %u", d->done[0], d->done[1]);
	else
	{
		memset(d, 0, sizeof *d);
		d->mark = FILM_MARK;
		d->version = FILM_VERSION;
		d->film = FILM_FILM;
		d->from[0] = d->end[0] = FILM_DATA;
		if (!(g_film_file = file(FILM_NAME, FILE_NEW))) return 3;
		{ /* a full drive shows now */
			u32 io[2], to[2];
			to[0] = FILM_RESERVED;
			to[1] = 0;
			if (NtSetInformationFile(g_film_file, io, to, 8, KERNEL_SET_SIZE) < 0)
			{
				size_to(g_film_file, 0);
				NtClose(g_film_file);
				return 3;
			}
		}
		if (!film_save())
		{
			NtClose(g_film_file);
			return 3;
		}
	}
	d->enough = 0;
	g_job.from[0] = g_from;
	g_job.to[0] = g_to;
	g_job.put = film_put;
	g_job.save = film_save;
	g_job.track = d->done[0] == FILM_PICTURES;
	g_job.picture = d->done[g_job.track];
	g_film_first = film_cost(g_job.track, g_job.picture);
	g_film_start = GetTickCount();
	port_first_start_film = 1;
	if (!port_sections("Hfilm", 1)) r = FILM_MEMORY;
	while (r == FILM_OK && d->done[1] != FILM_PICTURES) /* the film's own pictures first: with those it can be played */
	{
		g_job.track = d->done[0] == FILM_PICTURES;
		if (g_job.track && !d->from[1]) d->from[1] = d->end[1] = d->end[0] + 4095 & ~4095u;
		r = film_build(&g_job);
		port_log("setup: film, track %d: %u pictures, %u bytes, %u ms, result %d", g_job.track + 1, d->done[g_job.track],
			d->end[g_job.track] - d->from[g_job.track], GetTickCount() - t, r);
	}
	port_sections("Hfilm", 0);
	port_first_start_film = 0;
	if (d->done[0] == FILM_PICTURES)
	{
		if (r != FILM_OK) d->enough = 1; /* stopped or failed after the first track: it stays a film of 30 */
		film_save();
		size_to(g_film_file, d->done[1] ? d->end[1] : d->end[0]);
	}
	else
		size_to(g_film_file, 0);
	NtClose(g_film_file);
	return r == FILM_DRIVE ? 3 : r == FILM_MEMORY ? 4 : r == FILM_OTHER ? 5 : 2;
}
/* how far, of 1000. Seconds still to go in *left, -1: not known yet. Returns that, *picture: of both tracks together */
int port_first_start_film_done(int *left, int *picture)
{
	u32 t = GetTickCount() - g_film_start;
	int track = g_job.track, v = film_cost(track, g_job.picture);
	*picture = track * FILM_PICTURES + g_job.picture;
	*left = t < 8000 || v - g_film_first < 12 ? -1 : (int)(t / 1000.f * (1000 - v) / (v - g_film_first));
	return v;
}
void port_first_start_stop(void)
{
	if (port_first_start_film) g_job.stop = 1;
}
int port_first_start_direct(void) { return g_direct; } /* the choices are made already: straight to work */

/* ---- the memory the menu's level leaves unused, about 20 MB: the intro film borrows it, all from the game's thread. The film plays when
   that level is loaded already, and the texture cache may have it then (texture_pieces.h). While a film plays the cache does not use it, so
   it is taken back and handed over again afterwards. 0: not to be had */
static u32 g_idle[2];
static int g_borrowed;
void port_texmem_section(void *start);
int port_first_start_idle(u32 *from, u32 *to)
{
	if (g_idle[1] <= g_idle[0] || port_opt[O_lent_sound_cache] || port_opt[O_cold_pages] || port_first_start_state == 1) return 0;
	if (!port_first_start_holds)
	{
		port_texmem_section(0);
		g_borrowed = 1;
	}
	*from = g_idle[0] + 4095 & ~4095ul;
	*to = g_idle[1] & ~4095ul;
	return 1;
}
void port_first_start_idle_end(void)
{
	if (g_borrowed && g_idle[1]) port_texmem_section((void *)g_idle[1]);
	g_borrowed = 0;
}
/* ---- a level is loaded: is it the menu, and is what it needs there? 1: its free memory from..to stays free */
int port_first_start_level(int menu, u32 map, u32 from, u32 to)
{
	int i;
	port_first_start_holds = 0;
	g_idle[0] = menu ? from : 0;
	g_idle[1] = menu ? to : 0;
	g_borrowed = 0;
	if (!menu || !port_hd || port_size_shown() >= SIZES) return 0; /* the original output keeps the original pictures */
	g_map = map;
	for (i = 0; i < SIZES; i++) g_have[i] = look(i);
	g_film = port_set[S_film] && port_film_needs(0);
	g_direct = g_have[port_size_shown()];
	if (g_direct && !g_film) return 0;
	g_from = from + 4095 & ~4095ul;
	g_to = to & ~4095ul;
	if (g_to < g_from + 18 * 1048576)
	{
		port_log("setup: only %d KB free, left out", (int)(g_to - g_from) >> 10);
		return 0;
	}
	port_log("setup: needed, %d KB free at %x", (int)(g_to - g_from) >> 10, g_from);
	port_first_start_state = port_first_start_done = 0;
	return port_first_start_holds = 1;
}
int port_first_start_have(int size) { return g_have[size]; }

/* ---- memory for the work: a list of pieces, neighbours joined when one is given back */
struct piece {
	u32 size, free, pad[2];
};
static struct piece *g_pool, *g_end;
static void pool(u32 from, u32 to)
{
	g_pool = (struct piece *)from;
	g_end = (struct piece *)(to & ~15ul);
	g_pool->size = (u32)g_end - from;
	g_pool->free = 1;
}
#define NEXT(p) ((struct piece *)((char *)(p) + (p)->size))
static void *pool_new(u32 n)
{
	struct piece *p, *q;
	n = (n + 15 & ~15ul) + sizeof *p;
	for (p = g_pool; p < g_end; p = NEXT(p))
		if (p->free)
		{
			while ((q = NEXT(p)) < g_end && q->free) p->size += q->size;
			if (p->size < n) continue;
			if (p->size >= n + 64)
			{
				q = (struct piece *)((char *)p + n);
				q->size = p->size - n;
				q->free = 1;
				p->size = n;
			}
			p->free = 0;
			return p + 1;
		}
	return 0;
}
static void pool_free(void *a) { ((struct piece *)a - 1)->free = 1; }

/* ---- the work */
static int g_before, g_share, g_all, g_tiles, g_tile; /* in what the sizes cost, see g_cost */
static int const g_cost[SIZES] = { 74, 49, 54 };
enum { FILM_COST = 800 };
static void step(int done, int all)
{
	g_tiles = all;
	g_tile = done;
	port_first_start_done = (int)((g_before + (float)g_share * done / all) * 1000.f / g_all);
}
static void part(int tenths)
{
	if (g_tiles) port_first_start_done = (int)((g_before + (float)g_share * (g_tile + tenths * .1f) / g_tiles) * 1000.f / g_all);
}
#define LOGO_ALLOC(n) pool_new(n)
#define LOGO_FREE(p) pool_free(p)
#define LOGO_STEP(done, all) step(done, all)
#define LOGO_PART(tenths) part(tenths)
#include "port/menu/logo_shapes.h"
static void unpack(u8 const *b, int blocks, int w, int h, u8 *to) /* DXT5, blocks: in a row of the picture; to: R G B A */
{
	int x, y, i, c;
	for (y = 0; y < h; y += 4)
		for (x = 0; x < w; x += 4)
		{
			u8 const *q = b + (y / 4 * blocks + x / 4) * 16;
			int a[8], p[4][3], c0 = q[8] | q[9] << 8, c1 = q[10] | q[11] << 8;
			a[0] = q[0];
			a[1] = q[1];
			for (i = 2; i < 8; i++)
				a[i] = a[0] > a[1] ? ((8 - i) * a[0] + (i - 1) * a[1]) / 7
					: i == 6       ? 0
					: i == 7       ? 255
								   : ((6 - i) * a[0] + (i - 1) * a[1]) / 5;
			for (i = 0; i < 2; i++)
			{
				int v = i ? c1 : c0, r = v >> 11, g = v >> 5 & 63, l = v & 31;
				p[i][0] = r << 3 | r >> 2;
				p[i][1] = g << 2 | g >> 4;
				p[i][2] = l << 3 | l >> 2;
			}
			for (c = 0; c < 3; c++)
			{
				p[2][c] = (2 * p[0][c] + p[1][c]) / 3;
				p[3][c] = (p[0][c] + 2 * p[1][c]) / 3;
			}
			for (i = 0; i < 16; i++)
			{
				u8 *d = to + ((y + (i >> 2)) * w + x + (i & 3)) * 4;
				int k = q[12 + (i >> 2)] >> (i & 3) * 2 & 3, half = i >> 3;
				u32 n = q[2 + half * 3] | q[3 + half * 3] << 8 | q[4 + half * 3] << 16;
				d[0] = p[k][0];
				d[1] = p[k][1];
				d[2] = p[k][2];
				d[3] = a[n >> (i & 7) * 3 & 7];
			}
		}
}
static u8 g_first[4];
static int save(int size, u8 *picture)
{
	u32 at;
	int ok;
	void *h = file("", FILE_FOLDER);
	if (h) NtClose(h);
	if (!(h = logo(size, FILE_NEW))) return 0;
	g_head.mark = 0;
	ok = put(h, 0, &g_head, sizeof g_head);
	for (at = 0; ok && at < g_head.bytes; at += PIECE)
		ok = put(h, sizeof g_head + at, picture + at, g_head.bytes - at < PIECE ? g_head.bytes - at : PIECE);
	if (ok)
	{
		u32 io[2];
		ok = NtFlushBuffersFile(h, io) >= 0;
		g_head.mark = MARK;
		ok = ok && put(h, 0, &g_head, sizeof g_head);
		NtFlushBuffersFile(h, io);
	}
	NtClose(h);
	if (ok) g_have[size] = 1;
	return ok;
}
static u32 EXP work(void *nothing)
{
	int size, i, m = 0x9f80, was = 0, state = 2;
	u8 *dxt = (u8 *)g_from, *src, *out;
	u32 room = g_from + LOGO_W * LOGO_H, start = GetTickCount();
	__asm__ volatile("ldmxcsr %0" : : "m"(m)); /* numbers next to nothing are nothing: they cost 100 times as much */
	for (g_before = size = 0; size < SIZES; size++, was = 0)
		if (g_mask >> size & 1)
		{
			float s = g_lines[size] / 480.f;
			int w = (int)(LOGO_W * s + .5f), h = (int)(LOGO_H * s + .5f), pitch = w * 4 + 63 & ~63;
			u32 t = GetTickCount();
			port_first_start_size = size;
			g_share = g_cost[size];
			g_tiles = 0;
			memset(&g_head, 0, sizeof g_head);
			g_head.version = VERSION;
			g_head.map = g_map;
			if (g_first[0]) /* 0: not the usual picture, only the note that there is nothing to do */
			{
				pool(room, g_to);
				logo_failed = 0;
				src = pool_new(LOGO_W * LOGO_H * 4);
				out = pool_new(pitch * h);
				if (!src || !out)
				{
					state = 4;
					break;
				}
				unpack(dxt, LOGO_W / 4, LOGO_W, LOGO_H, src);
				if (!logo_draw(src, LOGO_W, LOGO_H, out, pitch, s))
				{
					state = 4;
					break;
				}
				for (i = 0; i < pitch * h; i += 4)
				{
					u8 r = out[i];
					out[i] = out[i + 2];
					out[i + 2] = r;
				}
				g_head.w = w;
				g_head.h = h;
				g_head.pitch = pitch;
				g_head.bytes = pitch * h;
			}
			else
				out = 0;
			if (!save(size, out))
			{
				state = 3;
				break;
			}
			g_before += g_share;
			port_log("setup: logo for %d lines, %d x %d, %u ms, %d outlines", g_lines[size], w, h, GetTickCount() - t, logo_lines);
		}
	if (state == 2 && g_job.on)
	{
		g_share = FILM_COST;
		state = film();
	}
	if (state == 2) port_first_start_done = 1000;
	port_log("setup: over, %u ms, state %d", GetTickCount() - start, state);
	port_first_start_state = state;
	return 0;
}
/* mask: a bit per size. dxt: the logo as the graphics chip has it, 1024 x 256 DXT5; 0: it is something else */
void port_first_start_start(int mask, u8 const *dxt)
{
	void *h;
	int i;
	if (port_first_start_state == 1) return;
	for (g_mask = g_all = i = 0; i < SIZES; i++)
		if (mask >> i & 1 && !g_have[i])
		{
			g_mask |= 1 << i;
			g_all += g_cost[i];
		}
	g_job.stop = 0;
	if ((g_job.on = port_set[S_film] && port_film_needs(0))) g_all += FILM_COST;
	if (!g_all || !port_first_start_holds)
	{
		port_first_start_state = 2;
		return;
	}
	if (g_job.on) /* the film needs more memory than the level leaves: a part of the textures', as for playing one */
	{
		enum { LENT = 9 << 20 };
		if (!(g_lent = texture_cache_steal_memory(LENT)) || !port_idle_memory_films(1))
		{
			port_log("!setup: no memory for the film");
			g_job.on = 0;
			if (!g_mask)
			{
				port_first_start_state = 4;
				return;
			}
		}
		else
		{
			g_job.from[1] = (u32)g_lent;
			g_job.to[1] = g_job.from[1] + LENT;
		}
	}
	g_first[0] = dxt != 0;
	if (dxt)
		for (i = 0; i < LOGO_H / 4; i++) memcpy((u8 *)g_from + i * LOGO_W * 4, dxt + i * 4096, LOGO_W * 4);
	port_first_start_done = 0;
	port_first_start_state = 1;
	if (!(h = CreateThread(0, 131072, work, 0, 0, 0)))
	{
		port_first_start_state = 4;
		return;
	}
	SetThreadPriority(h, -1);
	CloseHandle(h);
}
/* the game's thread, when the work is over: gives back what was lent */
void port_first_start_end(void)
{
	port_first_start_holds = 0;
	if (port_set[S_film] && !port_film_there())
	{ /* stopped or failed: the original film, and no second try at every start */
		port_set[S_film] = 0;
		port_settings_save();
	}
	if (g_lent)
	{
		texture_cache_return_memory();
		g_lent = 0;
		port_bink_memory();
		port_idle_memory_films(0);
	}
}
