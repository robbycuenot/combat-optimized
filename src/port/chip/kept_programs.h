/* Corner programs kept in memory in the form the chip reads, as the corner lists in corner_lists.c (which includes this): an object pass loads 60 to 80 of them, 40 to 50 KB, each copied word by word through
   the processor. Here the stream jumps to a kept copy which ends with a jump back. The same rules as for the lists: the jump back (and the row the program goes to) is written just before each use,
   so a copy is used again only when the chip has passed the fence after its last use. No free copy and no room: copied as before. The programs are constant tables of ours, the same on all maps. */
typedef unsigned char u8;
#ifdef REUSE_BITS
enum { PROGRAM_SPACE = 10 * 1024 };
#else
enum { PROGRAM_SPACE = 12 * 1024 };
#endif
enum { PROGRAMS = 96, PROGRAM_HEADS = 64 };	/* 48 KB; copies are at most 136 rows + 20 words */
static struct program { u32 const *code; u32 time; u16 at, end; u8 next; } g_programs[PROGRAMS];	/* at, end: first word and the jump back, in words from g_program_space; next: 1 + number of the next with the same head */
static u8 g_program_first[PROGRAM_HEADS]; static u32 *g_program_space, g_program_used, g_program_last; static int g_program_count, g_program_failed, g_program_full;
__attribute__((used)) u32 port_program_stats[4];	/* jumped, copies made, copied as before, emptied */

/* is the chip in one of the programs? then the place it will jump back to, as in port_where_c */
static u32 program_where(u32 at)
{
	int i; if (!g_program_space || at < (u32)g_program_space || at >= (u32)(g_program_space + PROGRAM_SPACE)) return 0;
	for (i = 0; i < g_program_count; i++)
	{
		struct program *l = &g_programs[i];
		if (at >= (u32)(g_program_space + l->at) && at <= (u32)(g_program_space + l->end) + 4) return (g_program_space[l->end] & 0x0ffffffc) | 0x80000000;
	}
	return 0;
}
/* code: a word with the number of rows in its upper half, then the rows of four words. 1: sent */
int port_program_jump(u32 const *code, u32 row)
{
	u32 *dev = *(u32 **)0x192390, done, rows = code[0] >> 16, *p; struct program *l; u8 *head, k;
	if (g_program_failed || !g_space || g_lent) return 0;		/* not before the lists have their memory: the first loading screen needs it */
	if (!g_program_space)
	{
		if (port_out_h > 540) { g_program_failed = 1; return 0; }		/* no memory to spare there */
#ifdef REUSE_BITS	/* the frozen game cannot give memory: the end of its room for lists */
		g_program_space = g_space + SPACE;
#else
		if (!(g_program_space = MmAllocateContiguousMemoryEx(PROGRAM_SPACE * 4, 0, 0x3ffb000, 0x1000, 0x404))) { g_program_failed = 1; port_log("!no memory for kept programs"); return 0; }
#endif
	}
	done = **(u32 volatile **)(dev + 0x3f0 / 4);
	if (g_program_full > 2000)
	{	/* perhaps other programs are wanted now than when it was filled: anew, when the chip has left all of them */
		if ((long)(done - g_program_last) < 0) return 0;
		for (k = 0; k < PROGRAM_HEADS; k++) g_program_first[k] = 0;
		g_program_count = g_program_used = g_program_full = 0; port_program_stats[3]++;
	}
	head = &g_program_first[((u32)code >> 4 ^ (u32)code >> 10) & (PROGRAM_HEADS - 1)];
	for (l = 0, k = *head; k; k = l->next, l = 0) if (l = &g_programs[k - 1], l->code == code && (long)(done - l->time) >= 0) break;
	if (!l)
	{
		u32 n = rows * 4, i, c; u32 const *s = code + 1;
		if (g_program_count == PROGRAMS || g_program_used + n + (n + 31) / 32 + 3 > PROGRAM_SPACE) { g_program_full++; port_program_stats[2]++; return 0; }
		l = &g_programs[g_program_count]; l->code = code; l->at = g_program_used; p = g_program_space + g_program_used;
		p[0] = 0x41e9c; p[1] = row; p += 2;
		for (; n; n -= c) { c = n < 32 ? n : 32; *p++ = c << 18 | 0xb00; for (i = 0; i < c; i++) *p++ = *s++; }
		l->end = p - g_program_space; g_program_used = (l->end + 1 + 7) & ~7; l->next = *head; *head = ++g_program_count; port_program_stats[1]++;
	}
	p = ((u32 *(__stdcall *)(void *))0x188660)(dev);			/* XMETAL_StartPush */
	g_program_space[l->at + 1] = row;
	g_program_space[l->end] = ((u32)(p + 1) & 0x0fffffff) | 1;
	*p = ((u32)(g_program_space + l->at) & 0x0fffffff) | 1; dev[0] = (u32)(p + 1);
	l->time = g_program_last = dev[0x1c / 4];
	port_program_stats[0]++;
	return 1;
}
