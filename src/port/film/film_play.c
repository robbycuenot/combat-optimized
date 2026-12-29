/* Plays the enhanced intro film made by film_make.c. The game's own film goes on underneath as always, without its picture: its sound, its
   clock, the buttons that skip it and what comes after stay the game's. A thread reads ahead; every refresh of the television shows the
   next picture, put right when it runs away from the film's clock. bink_playback.c has the rest. */
#include "port/system/port.h"
#include "port/film/film_format.h"
#include "port/film/film_unpack.h"
#include <xmmintrin.h>
typedef unsigned long u32;
#define EXP __stdcall
void *EXP CreateThread(void *, u32, u32(EXP *)(void *), void *, u32, u32 *);
int EXP SetThreadPriority(void *, int);
int EXP CloseHandle(void *);
void EXP Sleep(u32);
u32 EXP WaitForSingleObject(void *, u32);
void port_log(char const *, ...);
void *memcpy(void *, void const *, unsigned);
void *memset(void *, int, unsigned);
void *port_film_open(struct film_file_head *head);
int port_film_read(void *h, u32 at, void *to, u32 n);
void port_film_close(void *h);
int port_first_start_idle(u32 *from, u32 *to);
void port_first_start_idle_end(void);
enum { CHUNK = 0x40000, SPARE = FILM_LARGEST + 4095 & ~4095, SLOTS = 3, SLOT = 4096 * (FILM_BH + 1) };
int port_film_play; /* it is this film that plays */
/* the film's own pictures and the ones between: each its part of the file, its ring and its picture unpacked */
static struct track {
	char *ring;
	u32 *dxt, from, end;
	u32 volatile read, used;
	int at, drawn /* how many were new */, same /* the piece was empty */, late;
} g_t[2];
static struct film_file_head g_h;
static void *g_file, *g_thread;
static char *g_slot;
static u32 g_room;
static int volatile g_quit, g_bad, g_tracks;
static int g_pic, g_now, g_shown, g_long, g_jumps, g_low;
static u32 g_frame, g_since, g_last, g_slow, g_work,
	g_worst; /* the last three: refreshes that were missed; time for a picture, all and the longest */
/* The picture stands still for the first 4.8 seconds, and what is read ahead is full long before. The fastest 2 MB of that tell how fast
   the drive is; under 20 MB/s only the film's own pictures are read from then on. A drive that is a little too slow for 60 is found later:
   once both rings were half full, the film's own pictures come first, so only the ones between run out (tools/film/drive.py plays it from
   drives of 8 to 90 MB/s: none waits from 13 on) */
enum { TIMED = 8, SLOW_DRIVE = 20 };
static int g_speed; /* MB/s, 0: not known yet */
static u32 EXP reader(void *nothing)
{
	u32 since = STALL_NOW(), best = ~0u, now;
	int chunks = 0;
	while (!g_quit)
	{
		struct track *t = 0;
		int k, left = 0; /* the one with less in store */
		for (k = 0; k < g_tracks; k++)
		{
			struct track *q = g_t + k;
			if (q->read >= q->end) continue;
			left = 1;
			if (q->read + CHUNK <= q->used + g_room && (!t || q->read - q->used < t->read - t->used)) t = q;
		}
		if (g_speed && g_tracks == 2 && g_t[0].read < g_t[0].end && g_t[0].read - g_t[0].used < g_room / 2) t = g_t;
		if (!left) break;
		if (!t)
		{
			Sleep(3);
			continue;
		}
		if (!port_film_read(g_file, t->read, t->ring + (t->read - t->from) % g_room, CHUNK))
		{
			g_bad = 1;
			break;
		}
		t->read += CHUNK;
		if (g_speed) continue;
		if (++chunks % TIMED == 0)
		{
			now = STALL_NOW();
			if (now - since < best) best = now - since;
			since = now;
		}
		if (best != ~0u && g_t[0].read - g_t[0].used >= g_room / 2 && (g_tracks == 1 || g_t[1].read - g_t[1].used >= g_room / 2))
		{
			g_speed = (int)((u32)TIMED * CHUNK / (best / port_mhz + 1)) + 1;
			if (g_speed < SLOW_DRIVE) g_tracks = 1;
		}
	}
	return 0;
}
/* Everything lies in the unused memory of the menu's level, the textures too: show() writes past the processor's cache, so the chip sees
   them. memory: a part of the texture cache, 4 KB aligned, if that level's is not to be had. 0: play the original */
int port_film_play_start(char *memory, u32 bytes)
{
	u32 fixed, from, to;
	int k;
	port_film_play = 0;
	if (!(g_file = port_film_open(&g_h))) return 0;
	g_tracks = g_h.done[1] == FILM_PICTURES && port_running[0] != 3 ? 2 : 1; /* 1080 lines: 30 pictures per second are all there is */
	if (port_first_start_idle(&from, &to) && to - from > bytes)
	{
		memory = (char *)from;
		bytes = to - from;
	}
	for (;; g_tracks--)
	{
		if (!g_tracks)
		{
			port_log("!film: %u KB are not enough, the original plays", bytes >> 10);
			port_film_close(g_file);
			port_first_start_idle_end();
			return 0;
		}
		fixed = SLOT * SLOTS + g_tracks * (FILM_DXT + SPARE);
		if (bytes >= fixed + g_tracks * 8 * CHUNK) break;
	}
	g_slot = memory;
	memory += SLOT * SLOTS;
	g_room = (bytes - fixed) / g_tracks / CHUNK * CHUNK;
	memset(g_t, 0, sizeof g_t);
	for (k = 0; k < g_tracks; k++)
	{
		struct track *t = g_t + k;
		t->dxt = (u32 *)memory;
		memset(memory, 0, FILM_DXT);
		memory += FILM_DXT;
		t->ring = memory += SPARE;
		memory += g_room;
		t->from = t->read = t->used = g_h.from[k];
		t->end = g_h.end[k];
		t->at = -1;
	}
	g_quit = g_bad = g_speed = g_now = g_long = g_jumps = 0;
	g_shown = g_pic = -1;
	g_low = 0x7fffffff;
	g_frame = g_slow = g_work = g_worst = 0;
	if (!(g_thread = CreateThread(0, 16384, reader, 0, 0, 0)))
	{
		port_film_close(g_file);
		port_first_start_idle_end();
		return 0;
	}
	SetThreadPriority(g_thread, 1);
	port_log("film: enhanced, %d pictures per second, %d x %u KB ahead", g_tracks * 30, g_tracks, g_room >> 10);
	return port_film_play = 1;
}
void port_film_play_stop(void)
{
	if (!port_film_play) return;
	g_quit = 1;
	WaitForSingleObject(g_thread, ~0ul);
	CloseHandle(g_thread);
	port_film_close(g_file);
	port_film_play = 0;
	port_first_start_idle_end();
	port_log(
		"film: up to picture %d, %d + %d times late, %d jumps, at least %d KB ahead, %u refreshes missed, a picture takes %u us, at most %u, drive %d MB/s%s%s",
		g_pic, g_t[0].late, g_t[1].late, g_jumps, g_low >> 10, g_slow, g_work / (g_pic + 2) * 256 / port_mhz, g_worst / port_mhz, g_speed,
		g_t[1].dxt && g_tracks == 1 ? ", WENT ON WITH 30" : "", g_bad ? ", READING FAILED" : "");
}
void *port_film_play_slot(int i) { return g_slot + i * SLOT; }
static int unpack_next(struct track *t) /* the track's next picture into t->dxt. 0: not here yet */
{
	u32 at = t->used, n, q, *p;
	if (g_bad || at + 4 > t->read || at >= t->end) return 0;
	n = *(u32 *)(t->ring + (at - t->from) % g_room);
	if (n > FILM_LARGEST)
	{
		g_bad = 1;
		return 0;
	}
	if (at + 4 + n > t->read) return 0;
	if ((int)(t->read - at) < g_low && t->read < t->end) g_low = t->read - at;
	if (n)
	{
		q = (at + 4 - t->from) % g_room;
		p = (u32 *)(t->ring + q);
		if (q + n > g_room)
		{ /* over the end: the first part in front of the rest */
			u32 k = g_room - q;
			memcpy(t->ring - k, p, k);
			p = (u32 *)(t->ring - k);
		}
		if (!film_play_unpack((unsigned *)t->dxt, (unsigned *)p, n))
		{
			g_bad = 1;
			return 0;
		}
		t->drawn++;
	}
	t->same = !n;
	t->used = at + 4 + n;
	t->at++;
	return 1;
}
static void show(u32 const *dxt) /* to the next texture: 2048 x 1024 of which 1280 x 960 are used, and a block more for the filter at the
                                    edges. 16:9 needs the middle only */
{
	int x, y, wide = port_hd && port_running[1] == 0;
	__m64 const *s;
	g_now = (g_now + 1) % SLOTS;
	y = wide ? FILM_BH / 8 - 1 : 0;
	s = (__m64 const *)dxt + y * FILM_BW;
	for (; y <= (wide ? FILM_BH - FILM_BH / 8 : FILM_BH); y++)
	{
		__m64 *d = (__m64 *)(g_slot + g_now * SLOT + y * 4096);
		if (y == FILM_BH) s -= FILM_BW;
		for (x = 0; x < FILM_BW; x++) _mm_stream_pi(d + x, s[x]);
		_mm_stream_pi(d + x, s[x - 1]);
		s += FILM_BW;
	}
	_mm_sfence();
	_mm_empty();
}
/* before every picture of the screen. frame: the film's own picture that is due. Returns which texture to draw */
int port_film_play_next(int frame)
{
	u32 now = STALL_NOW(), t;
	int due, want, n, k, i, id;
	if (g_pic >= 0)
	{
		if (now - g_last > (port_mhz * 1000) * 25)
		{
			g_slow += (now - g_last) / ((port_mhz * 1000) * 16);
			if (g_long < 4) g_long++;
		}
		else
			g_long = 0;
	}
	g_last = now;
	if (frame != (int)g_frame || g_pic < 0)
	{
		g_frame = frame;
		g_since = now;
	}
	due = frame * 2 + ((now - g_since) / (port_mhz * 1000) >= 16); /* in 60ths of a second */
	want = g_pic + (g_long == 4 ? 2 : 1);
	if (g_pic < 0 || want > due + 2 || want < due - 2)
	{
		if (g_pic >= 0)
		{
			if (g_jumps++ < 20) port_log("film: from %d to %d", g_pic, due);
		}
		want = due;
	}
	g_pic = want;
	if (want < 0) want = 0;
	if (want > FILM_PICTURES * 2 - 1) want = FILM_PICTURES * 2 - 1;
	n = want >> 1;
	i = (want & 1) && g_tracks == 2;
	for (k = 0; k < 4 && g_t[0].at < n; k++)
		if (!unpack_next(&g_t[0]))
		{
			g_t[0].late++;
			break;
		}
	if (i)
		for (k = 0; k < 4 && g_t[1].at < n; k++)
			if (!unpack_next(&g_t[1]))
			{
				if (++g_t[1].late == 3 && !g_bad)
				{
					g_tracks = 1;
					port_log("!film: the drive is too slow, on with 30 pictures per second from %d", want);
				}
				break;
			}
	if (i && (g_t[1].at != n || g_t[1].same)) i = 0; /* the film's own picture stays */
	id = g_t[i].drawn * 2 + i;
	if (g_t[i].drawn && id != g_shown)
	{
		show(g_t[i].dxt);
		g_shown = id;
	}
	t = STALL_NOW() - now;
	g_work += t >> 8;
	if (t > g_worst) g_worst = t;
	return g_now;
}
