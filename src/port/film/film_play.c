/* Plays the widescreen intro film made by film.c. The game's own film goes on underneath as always, without its picture: its sound, its clock, the buttons that skip it and what comes after stay the game's.
   A thread reads ahead; every refresh of the television shows the next picture, put right when it runs away from the film's clock. bink_playback.c has the rest. */
#include "port/system/port.h"
#include "port/film/film_format.h"
#include "port/film/film_unpack.h"
#include <xmmintrin.h>
typedef unsigned long u32;
#define EXP __stdcall
void *EXP CreateThread(void *, u32, u32 (EXP *)(void *), void *, u32, u32 *); int EXP SetThreadPriority(void *, int); int EXP CloseHandle(void *); void EXP Sleep(u32); u32 EXP WaitForSingleObject(void *, u32);
void port_log(char const *, ...); void *memcpy(void *, void const *, unsigned); void *memset(void *, int, unsigned);
void *port_film_open(struct film_file_head *head); int port_film_read(void *h, u32 at, void *to, u32 n); void port_film_close(void *h);
enum { CHUNK = 0x20000, SPARE = FILM_LARGEST + 4095 & ~4095, SLOTS = 3, SLOT = 4096 * 181 };
int port_film_play;				/* it is this film that plays */
static struct film_file_head g_h; static void *g_file, *g_thread; static char *g_ring, *g_slot; static u32 g_room, *g_dxt; static u32 volatile g_read, g_used; static int volatile g_quit, g_bad;
static int g_at, g_pic, g_now, g_late, g_jumps, g_low; static u32 g_frame, g_since, g_last, g_slow, g_work, g_worst;		/* the last three: refreshes that were missed; time for a picture, all and the longest */
static u32 EXP reader(void *nothing)
{
	while (!g_quit && g_read < g_h.end)
	{
		if (g_read + CHUNK > g_used + g_room) { Sleep(3); continue; }
		if (!port_film_read(g_file, g_read, g_ring + g_read % g_room, CHUNK)) { g_bad = 1; break; }
		g_read += CHUNK;
	}
	return 0;
}
/* memory: 4 KB aligned. 0: play the original */
int port_film_play_start(char *memory, u32 bytes)
{
	u32 fixed = SLOT * SLOTS + FILM_DXT + 4096 + SPARE; port_film_play = 0;
	if (bytes < fixed + 16 * CHUNK || !(g_file = port_film_open(&g_h))) return 0;
	g_slot = memory; g_dxt = (u32 *)(memory + SLOT * SLOTS); g_ring = memory + (fixed + 4095 & ~4095ul); g_room = (bytes - (g_ring - memory)) / CHUNK * CHUNK;
	memset(g_dxt, 0, FILM_DXT); g_read = 0; g_used = FILM_DATA; g_quit = g_bad = g_now = g_late = g_jumps = 0; g_at = g_pic = -1; g_low = 0x7fffffff; g_frame = g_slow = g_work = g_worst = 0;
	if (!(g_thread = CreateThread(0, 16384, reader, 0, 0, 0))) { port_film_close(g_file); return 0; }
	SetThreadPriority(g_thread, 1); port_log("film: widescreen, %u pictures a second, %u MB ahead", g_h.fps, g_room >> 20); return port_film_play = 1;
}
void port_film_play_stop(void)
{
	if (!port_film_play) return;
	g_quit = 1; WaitForSingleObject(g_thread, ~0ul); CloseHandle(g_thread); port_film_close(g_file); port_film_play = 0;
	port_log("film: up to picture %d, %d times late, %d jumps, at least %d KB ahead, %u refreshes missed, a picture takes %u us, at most %u%s", g_pic, g_late, g_jumps, g_low >> 10, g_slow, g_work / (g_pic + 2) * 256 / 733, g_worst / 733, g_bad ? ", READING FAILED" : "");
}
void *port_film_play_slot(int i) { return g_slot + i * SLOT; }
static int unpack_next(void)			/* the file's next picture into g_dxt. 0: not here yet, 1 there, 2 there and the same as before */
{
	u32 at = g_used, n, q, *p; 
	if (g_bad || at + 4 > g_read || at >= g_h.end) return 0;
	n = *(u32 *)(g_ring + at % g_room); if (n > FILM_LARGEST) { g_bad = 1; return 0; } if (at + 4 + n > g_read) return 0;
	if ((int)(g_read - at) < g_low && g_read < g_h.end) g_low = g_read - at;
	if (n)
	{
		q = (at + 4) % g_room; p = (u32 *)(g_ring + q);
		if (q + n > g_room) { u32 k = g_room - q; memcpy(g_ring - k, p, k); p = (u32 *)(g_ring - k); }	/* over the end: the first part in front of the rest */
		if (!film_play_unpack((unsigned *)g_dxt, (unsigned *)p, n)) { g_bad = 1; return 0; }
	}
	g_used = at + 4 + n; g_at++; return n ? 1 : 2;
}
static void show(void)				/* to the next texture: 2048 x 1024 of which 1280 x 720 are used, and a block more for the filter at the edges */
{
	__m64 const *s = (__m64 const *)g_dxt; int x, y; g_now = (g_now + 1) % SLOTS;
	for (y = 0; y < 181; y++) { __m64 *d = (__m64 *)(g_slot + g_now * SLOT + y * 4096); if (y == 180) s -= FILM_BW; for (x = 0; x < FILM_BW; x++) _mm_stream_pi(d + x, s[x]); _mm_stream_pi(d + x, s[x - 1]); s += FILM_BW; }
	_mm_sfence(); _mm_empty();
}
/* before every picture of the screen. frame: the film's own picture that is due. Returns which texture to draw */
int port_film_play_next(int frame)
{
	u32 now = STALL_NOW(), t; int due, want, r, any = 0, k;
	if (g_pic >= 0 && now - g_last > 733333 * 25) g_slow += (now - g_last) / (733333 * 16); g_last = now;
	if (frame != (int)g_frame || g_pic < 0) { g_frame = frame; g_since = now; }
	due = frame * 2 + ((now - g_since) / 733333 >= 16);		/* in 60ths of a second */
	want = g_pic + 1; if (g_pic < 0 || want > due + 2 || want < due - 2) { if (g_pic >= 0) { if (g_jumps++ < 6) port_log("film: from %d to %d", g_pic, due); } want = due; }
	g_pic = want; want = want * (int)g_h.fps / 60; if (want >= (int)g_h.pictures) want = g_h.pictures - 1;
	for (k = 0; k < 4 && g_at < want; k++) { r = unpack_next(); if (!r) { g_late++; break; } if (r == 1) any = 1; }
	if (any) show();
	t = STALL_NOW() - now; g_work += t >> 8; if (t > g_worst) g_worst = t;
	return g_now;
}
