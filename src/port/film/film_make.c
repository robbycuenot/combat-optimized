/* Makes the enhanced intro film, see film_format.h. This file is a section of its own in the xbe, only in memory while it works
   (port_first_start loads it), like the motion table FILMTAB. Every picture of the film is made large by film_enlarge.h; the ones between
   come from film_between.h. */
#include "port/system/port.h"
#include "port/film/film_format.h"
void port_log(char const *, ...);
void *memcpy(void *, void const *, unsigned);
void *memset(void *, int, unsigned);
int memcmp(void const *, void const *, unsigned);
#pragma code_seg(".filmc")
#pragma const_seg(".filmr")
#pragma data_seg(".filmd")
#pragma bss_seg(".filmz")
#include "port/film/film_between.h"
#include "port/film/film_enlarge.h"
typedef unsigned long U32;
#ifndef FILM_PC
typedef struct {
	U32 Width, Height, Frames, FrameNum;
} *HBINK;
HBINK __stdcall BinkOpen(char const *, U32);
void __stdcall BinkClose(HBINK);
long __stdcall BinkDoFrame(HBINK);
void __stdcall BinkNextFrame(HBINK);
#include "port/system/library.h"
long __stdcall BinkCopyToBuffer(HBINK, void *, long, U32, U32, U32, U32);
void __stdcall RADSetMemory(void *(__stdcall *)(U32), void(__stdcall *)(void *));
int port_film_table(void *to, U32 room);
int __stdcall SetThreadPriority(void *, int);
/* The film library reads ahead in a thread of its own, which asks again and again, without a pause, while somebody else has its lock. Here
   that somebody is a thread below normal: it would never get the processor to give the lock back, and both would stand still for good. So
   the library's thread goes below this one, and opening and closing happen at normal priority */
static void ahead(int below)
{
	void **reader = BINK_READER, *me = (void *)-2;
	if (!below) SetThreadPriority(me, 0);
	if (reader && reader[3]) SetThreadPriority(reader[3], below ? -2 : 0);
	if (below) SetThreadPriority(me, -1);
}
#else
#define ahead(below)
#endif
enum { FS = 921600, RING = 11 };
static struct film_job *J;
static U32 at_[2];
static int full;
static u8 *ring[RING];
static int got, first;
static u32 *dxt[2], *out_;
static int turn, before;
static HBINK film;
static void *room(U32 n)
{
	int i;
	U32 a;
	for (i = 0; i < 2; i++)
	{
		a = at_[i] + 63 & ~63ul;
		if (a + n <= J->to[i])
		{
			at_[i] = a + n;
			return (void *)a;
		}
	}
	full = 1;
	return 0;
}
static void *__stdcall bink_new(U32 n)
{
	void *a = room(n + 64);
	if (!a) port_log("!film: no room for %u bytes of the film library", n);
	return a;
}
static void __stdcall bink_old(void *a) {}
/* picture i, R G B. They come in their order; the last RING are kept */
static u8 *pic(int i)
{
	while (got <= i)
	{
		BinkDoFrame(film);
		if (got >= first)
		{
			u8 *d = ring[got % RING];
			u32 const *s = (u32 const *)SC;
			int k;
			BinkCopyToBuffer(film, SC, W * 4, H, 0, 0, 0x80000003);
			for (k = 0; k < W * H; k += 4, d += 12, s += 4)
			{
#define SW(v) ((v) >> 16 & 255 | (v) & 0xff00 | ((v) & 255) << 16)
				u32 a = SW(s[0]), b = SW(s[1]), c = SW(s[2]), e = SW(s[3]);
				((u32 *)d)[0] = a | b << 24;
				((u32 *)d)[1] = b >> 8 | c << 16;
				((u32 *)d)[2] = c >> 16 | e << 8;
			}
		}
		if (++got < FILM_PICTURES) BinkNextFrame(film);
	}
	return ring[i % RING];
}
static int squeeze(u32 const *d, u32 const *p) /* p: the picture before, or 0. Bytes, 0: the same again */
{
	u32 *m = out_ + 1, *o = m + FILM_WORDS;
	int i, k, same = p != 0;
	for (i = 0; i < FILM_BLOCKS; i += 16)
	{
		u32 w = 0;
		for (k = 0; k < 16; k++, d += 2)
		{
			u32 c;
			if (p && d[0] == p[0] && d[1] == p[1])
				c = 0;
			else
			{
				same = 0;
				if (i + k >= FILM_BW && d[0] == d[-2 * FILM_BW])
				{
					if (d[1] == d[1 - 2 * FILM_BW])
						c = 1;
					else
					{
						c = 2;
						*o++ = d[1];
					}
				}
				else
				{
					c = 3;
					*o++ = d[0];
					*o++ = d[1];
				}
			}
			w |= c << k * 2;
			if (p) p += 2;
		}
		*m++ = w;
	}
	if (same) return 0;
	return (int)((char *)o - (char *)out_) - 4;
}
static int emit(int drawn) /* the picture in dxt[turn], or nothing new */
{
	int n = 0, k = J->track;
	if (drawn)
	{
		n = squeeze(dxt[turn], before ? dxt[!turn] : 0);
		before = 1;
		turn = !turn;
	}
	out_[0] = n;
	if (!J->put(J->head.end[k], out_, 4 + n)) return 0;
	J->head.end[k] += 4 + n;
	return 1;
}
static int make(u8 const *t) /* one track */
{
	static ent E[FILM_PICTURES + 1];
	static u8 const *RT[FILM_PICTURES + 1], *MT[FILM_PICTURES + 1];
	static int have[2];
	int i, k, n = FILM_PICTURES, start = J->head.done[J->track], drawn;

	have[0] = have[1] = -1;
	before = 0;
	got = 0;
	first = start > BACK ? start - BACK : 0;
	t += 8;
	for (i = 0; i < n; i++)
	{
		memcpy(E + i, t, 8);
		t += 8;
		RT[i] = t;
		t += 1 + *t * 3;
		if (E[i].fb == 2)
		{
			unsigned z = t[0] | t[1] << 8 | t[2] << 16;
			t += 3;
			MT[i] = t;
			t += z;
		}
	}
	for (i = start; i < n; i++)
	{
		u8 *f[12];
		int m = 0, at = 0;
		J->picture = i;
		if (J->stop) return FILM_STOPPED;
		drawn = J->track ? E[i].fb : E[i].fa || i == start;
		if (drawn) pic(i + BACK < n ? i + BACK : n - 1);
		if (drawn && !J->track)
			for (k = i - BACK; k <= i + BACK; k++)
				if (k >= 0 && k < n)
				{
					if (k == i) at = m;
					f[m++] = pic(k);
				}
		if (drawn && J->track)
		{
			if (E[i].fb == 2)
			{
				for (k = 0; k < 2; k++)
				{
					int p = i + k;
					if (have[p & 1] != p)
					{
						u8 const *q = RT[p];
						int j;
						nrun = *q++;
						for (j = 0; j < nrun; j++, q += 3)
						{
							run[j * 2] = q[0] | q[1] << 8;
							run[j * 2 + 1] = run[j * 2] + q[2];
						}
						lift(p & 1, pic(p), E + p, p);
						have[p & 1] = p;
					}
				}
				mt_unpack(MT[i], CT);
				between(i & 1, i + 1 & 1, MID);
			}
			else
			{
				__m64 const *a = (__m64 const *)pic(i), *b = (__m64 const *)pic(i + 1);
				__m64 *o = (__m64 *)MID;
				for (k = 0; k < W * H * 3 / 8; k++) o[k] = _mm_avg_pu8(a[k], b[k]);
				_mm_empty();
			}
			for (k = i - BACK + 1; k <= i + BACK; k++)
			{
				if (k >= 0 && k < n) f[m++] = pic(k);
				if (k == i)
				{
					at = m;
					f[m++] = MID;
				}
			}
		}
		if (drawn) film_large(f, m, at, dxt[turn], SC);
		if (!emit(drawn)) return FILM_DRIVE;
		J->head.done[J->track] = i + 1;
		if (((i & 15) == 15 || i == n - 1) && !J->save()) return FILM_DRIVE;
	}
	return FILM_OK;
}
int film_build(struct film_job *j)
{
	int i, r, large = film_large_bytes();
	u8 *t;

	J = j;
	at_[0] = j->from[0];
	at_[1] = j->from[1];
	full = 0;
	turn = 0;
	if (large < 3 * W * H * 4) large = 3 * W * H * 4;
	RADSetMemory(bink_new, bink_old);
	ahead(0);
	if (!(film = BinkOpen("d:\\bink\\intro.bik", 0x80000 /* every picture */ | 0x4000 /* and no sound */))) return FILM_OTHER;
	if (film->Width != W || film->Height != H || film->Frames != FILM_PICTURES)
	{
		BinkClose(film);
		return FILM_OTHER;
	}
	ahead(1);
	t = room(1600000);
	SC = room(large);
	RL = room(W * H * 8);
	R = room(RW * H * 8);
	OV = room(W * H * 4);
	MID = room(FS + 16);
	BG = room(FS * 2 + 16);
	pan = room(W * 2);
	dxt[0] = room(FILM_DXT);
	dxt[1] = room(FILM_DXT);
	out_ = room(FILM_LARGEST);
	for (i = 0; i < RING; i++) ring[i] = room(FS + 16);
	port_log("film: %u + %u KB used of %u + %u", at_[0] - j->from[0] >> 10, at_[1] - j->from[1] >> 10, j->to[0] - j->from[0] >> 10,
		j->to[1] - j->from[1] >> 10);
	r = full || !port_film_table(t, 1600000) || memcmp(t, "COFILM01", 8) ? FILM_MEMORY : make(t);
	ahead(0);
	BinkClose(film);
	_mm_empty();
	return r;
}
