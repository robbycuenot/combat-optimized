/* Corner lists kept in memory in the form the graphics chip reads. Direct3D copies a model's list into its command stream for every draw; here the
   stream only jumps to a kept copy, and the copy ends with a jump back. The jump back is written just before each use, so a copy can be used again only
   when the chip has finished with it; until then another copy is made. No room: drawn the old way. */
#include "port/system/port.h"
typedef unsigned long u32; typedef unsigned short u16;
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(u32, u32, u32, u32, u32);
void __stdcall D3DDevice_DrawIndexedVertices(u32, u32, u16 const *);
void port_log(char const *, ...);
#ifndef LISTS_KB
#define LISTS_KB 512
#endif
#ifdef REUSE_BITS
#define SPACE (LISTS_KB * 256 - 10 * 1024)	/* offline check: the rest is for kept_programs.h */
#else
#define SPACE (LISTS_KB * 256)          /* in words */
#endif
enum { LISTS = 1024, SHORT = 48 };      /* shorter ones are not worth the jumps */
struct list { u16 const *source; u32 key, time; u16 at, next; };      /* at: where the copy starts, in eights of words; next: 1 + number of the next one with the same head. Two of these fill one line */
static struct list g_kept[LISTS] __attribute__((aligned(32))); static u16 g_first[1024]; static u32 *g_space, g_used, g_last; static int g_count, g_failed, g_emptying, g_since, g_lent;
__attribute__((used)) u32 port_list_stats[7];   /* jumped, copies made, drawn the old way, emptied, checked, wrong */
u16 *port_list_head;                    /* of the list drawn last */
#define START(l) (g_space + ((u32)(l)->at << 3))
static u16 strips_back[LISTS]; static u32 strips_before[LISTS];   /* copies made of runs: where the jump back is, and what was drawn last */
static inline u32 *back(struct list const *l) { u32 n = l->key >> 5; if (l->key >> 28) return START(l) + strips_back[l - g_kept];  return START(l) + 4 + n + (n <= 0x1ff ? n > 0 : (n + 0x1fe) / 0x1ff) + (l->key >> 3 & 2); }     /* the jump back, the last word of the copy */
void port_list_ahead(u16 const *head) { u32 k = *head; if (k) __builtin_prefetch(&g_kept[k - 1], 0, 3); }
void port_list_ahead_second(u16 const *head) { u32 k = *head; if (k && (k = g_kept[k - 1].next)) __builtin_prefetch(&g_kept[k - 1], 0, 3); }
void port_where(void); __attribute__((used)) void *port_where_kept = (void *)port_where;

#include "port/chip/kept_programs.h"

/* Direct3D asks where in its stream the chip is, but the chip is outside of it, in one of the lists: that counts as the place it will jump back to */
__attribute__((used)) u32 __cdecl port_where_c(u32 at)
{
	int lo = 0, hi = g_count - 1; u32 program = program_where(at);
	if (program) return program;
	while (lo <= hi)
	{
		int m = (lo + hi) / 2; struct list *l = &g_kept[m];
		if (at < (u32)START(l)) hi = m - 1; else if (at > (u32)back(l) + 4) lo = m + 1; else return (*back(l) & 0x0ffffffc) | 0x80000000;
	}
	return (*(volatile u32 *)0xFD00324C & ~1ul) | 0x80000000;
}
__attribute__((naked)) void port_where(void) { __asm__("pushl %ecx; pushl %edx; pushl %eax; call _port_where_c; addl $4, %esp; popl %edx; popl %ecx; ret"); }

/* While a level loads nothing is drawn from here, so the loading screen's pictures (308 KB) may use the room. The game asks Direct3D for new memory instead, and crashes if there is none. */
void *port_lists_lend(void)
{
	int i;
	if (g_lent) return 0;
	if (!g_space) { g_lent = 1; return 0; }        /* the first load of all: the intro movie needs memory too, so let the game ask for its 308 KB, and take ours only after it has given them back */
	((void (__stdcall *)(void))0x1885b0)();         /* D3D::KickOffAndWaitForIdle */
	for (i = 0; i < 1024; i++) g_first[i] = 0;
	g_count = g_used = g_emptying = 0; g_lent = 1; port_list_stats[3]++;
	return g_space;
}
void port_lists_take_back(void) { if (g_lent) { ((void (__stdcall *)(void))0x1885b0)(); g_lent = 0; } }

int port_tags_changed;
void port_lists_clear(void) { port_tags_changed++; if (g_count) g_emptying = 1; }     /* another map: the same addresses will hold other lists */

/* Option list_rings: the copies with the same head form a ring, and the head shows the one used longest ago. That one is nearly always free; in a chain with the newest first the chip was still busy with the
   first one or two, each of them another line of memory to look at. */
static int g_rings;
static void ring_add(struct list *l, u16 *head, u16 first, u16 before)	/* copy() has put it in front: make it the one used last */
{
	if (!first) l->next = *head; else { g_kept[before - 1].next = *head; l->next = first; *head = first; }
}

static struct list *copy(u32 type, u32 count, u16 const *s, u32 key, u16 *head)
{
	u32 need = count / 2 + count / 1000 + 12, *p, n, k; struct list *l;
	if (g_count == LISTS || g_used + need > SPACE)
	{	/* full: start afresh, but not all the time */
		extern int port_pictures; if (port_pictures - g_since > 200) { g_emptying = 1; g_since = port_pictures; }
		return 0;
	}
	l = &g_kept[g_count]; p = g_space + g_used;
	l->source = s; l->key = key; l->at = g_used >> 3; l->time = 0;
	*p++ = 0x417fc; *p++ = type;
	for (n = count / 2; n; n -= k)
	{
		k = n > 0x1ff ? 0x1ff : n; *p++ = 0x40001800 | k << 18;
		{ u32 i; for (i = 0; i < k; i++, s += 2) *p++ = *(u32 const *)s; }
	}
	if (count & 1) { *p++ = 0x41808; *p++ = *s; }
	*p++ = 0x417fc; *p++ = 0; *p++ = 1;
	g_used = ((p - g_space) + 7) & ~7; l->next = *head; *head = ++g_count; port_list_stats[1]++;
	return l;
}
static void check(struct list *l, u32 type, u32 count, u16 const *s)
{
	u32 const *p = START(l) + 2; u32 n, i, k; int bad = p[-1] != type;
	for (n = count / 2; n; n -= k) { k = *p++ >> 18 & 0x7ff; for (i = 0; i < k; i++, s += 2) bad |= *p++ != *(u32 const *)s; }
	if (count & 1) bad |= p[1] != *s;
	port_list_stats[4]++; port_list_stats[5] += bad;
}
#ifdef LISTS_FROM_OLD      /* offline check only: takes over the lists the frozen game had made in the old form */
struct old { u16 const *source; u32 key; u32 *start, *back; u32 time; struct old *next; }; extern struct old g_list[LISTS];
static void take_over(void)
{
	int i; static int once; if (once) return; once = 1;
	for (i = 0; i < g_count; i++)
	{
		struct old *o = &g_list[i]; u16 *head = &g_first[((u32)o->source >> 4 ^ (u32)o->source >> 11 ^ o->key >> 4) & 1023];
		g_kept[i].source = o->source; g_kept[i].key = o->key; g_kept[i].time = o->time; g_kept[i].at = (o->start - g_space) >> 3; g_kept[i].next = *head; *head = i + 1;
		if (back(&g_kept[i]) != o->back) *(int *)0 = 0;
	}
	if ((g_rings = port_opt[O_list_rings])) for (i = 0; i < 1024; i++) if (g_first[i]) { u16 k = g_first[i]; while (g_kept[k - 1].next) k = g_kept[k - 1].next; g_kept[k - 1].next = g_first[i]; }
}
#else
#define take_over()
#endif
#include "port/models/strips_lists.h"
void port_draw_list(u32 type, u32 count, u16 const *s)
{
	struct strips_part const *cut = strips_wish.part;
	u32 *dev = *(u32 **)0x192390, done, key = count << 4 | type, *p; struct list *l; u16 *head, k, first = 0, before = 0;
	if (!port_opt[O_corner_lists] || count < SHORT || g_failed || g_lent) goto old;
	if (!g_space && !(g_space = MmAllocateContiguousMemoryEx(SPACE * 4, 0, 0x3ffb000, 0x1000, 0x404))) { g_failed = 1; port_log("!no memory for kept lists"); goto old; }
	take_over();
#ifdef STRIPS_RUN	/* for an offline check that is not in the repository: empty lists, as after loading */
	{ static int once; if (!once) { once = 1; g_space = (u32 *)0x84000000; g_count = g_used = g_emptying = 0; for (key = 0; key < 1024; key++) g_first[key] = 0; key = count << 4 | type; } }
#endif
	if (g_rings != port_opt[O_list_rings]) { g_rings = port_opt[O_list_rings]; g_emptying = 1; }	/* the other kind of chain: begin again */
	done = **(u32 volatile **)(dev + 0x3f0 / 4);
	if (g_emptying)
	{
		if ((long)(done - g_last) < 0) goto old;
		for (key = 0; key < 1024; key++) g_first[key] = 0;
		g_count = g_used = g_emptying = 0; port_list_stats[3]++; key = count << 4 | type;
	}
	if (cut) key |= 1ul << 28;      /* never taken for the plain copy */
	port_list_head = head = &g_first[((u32)s >> 4 ^ (u32)s >> 11 ^ count) & 1023];
	if (g_rings)
	{
		l = 0;
		if ((k = first = *head)) do
		{
			l = &g_kept[k - 1];
			if (l->source == s && l->key == key && (long)(done - l->time) >= 0) { *head = l->next; break; }
			before = k; k = l->next; l = 0;
		}
		while (k != first);
	}
	else for (l = 0, k = *head; k; k = l->next, l = 0) if (l = &g_kept[k - 1], l->source == s && l->key == key && (long)(done - l->time) >= 0) break;
	if (cut)
	{
		if (!l) { if (!(l = strips_copy(cut, key, head))) goto old; if (g_rings) ring_add(l, head, first, before); }
		strips_links(l, cut, strips_wish.mask); strips_stats[5]++;
	}
	else
	{
		if (!l) { if (!(l = copy(type, count, s, key, head))) goto old; if (g_rings) ring_add(l, head, first, before); }
		if (port_opt[O_corner_lists] == 2) check(l, type, count, s);
	}
	{ extern void __attribute__((thiscall)) port_SetStateVB(u32 *, u32); port_SetStateVB(dev, dev[0x478 / 4]); }   /* CDevice::SetStateVB, as the original does */
	p = ((u32 *(__stdcall *)(void *))0x188660)(dev);                                                /* XMETAL_StartPush */
	*back(l) = ((u32)(p + 1) & 0x0fffffff) | 1;
	*p = ((u32)START(l) & 0x0fffffff) | 1; dev[0] = (u32)(p + 1);
	l->time = g_last = dev[0x1c / 4];                                                               /* the next fence will carry this number */
	port_list_stats[0]++;
	return;
old:
	port_list_stats[count < SHORT ? 6 : 2]++;
	D3DDevice_DrawIndexedVertices(type, count, s);
}
