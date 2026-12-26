/* page8: level data that only the processor reads is taken out of the 22 MB of the tags, page by page, and fetched again from the level's file on the disk (z:\cache00n.map).
   Every address stays what it was. Included by cache_files.c; interface: page8.h. The part between the marks also runs on the PC, on real level data (agents/page8.unit.c).

   WHERE. The chip knows no page tables, and our own drawing code finds corners with (Data | 0x80000000). So whatever the chip reads must lie where its address says: the corners of models
   (after the tag index) and of the level section (at the end). Between them, on all ten levels, 0x808c3880 to 0x81109dc0 holds nothing for the chip. The run for the chip, PAGE8_RUN, is cut out there,
   at the start of the program, for good: physical 0xc00000 to 0xf84000. The level's own data with those addresses lies on other pages, most of them pages from behind animations.
   THE KERNEL. Its list of physical pages (0x83ff0000) IS the page table of the addresses 0x80000000 and up: entry i says who owns page i, and also what address 0x80000000 + i * 4096 leads to. An entry with
   bit 0 clear means "free page" to it, unless bit 16 (in use) and a count in bits 1 to 15 (locked: do not move) are set. So an address with nothing behind it gets PAGE8_NOTHING, never 0, and before another
   program starts every entry is put back as it was (port_cold_end), because the kernel frees and hands over memory by these entries. The run is an allocation of its own, with its own end mark.
   NO CACHE HAS TO BE EMPTIED: first and second level cache go by physical address and all of this is ordinary cached memory. Only the processor's memory of page tables: invlpg after every change.
   READING goes through two buffers outside the block, into which the disk writes; then the page is mapped and filled in one go, interrupts off (about 10 us): nobody can see half of it.
   THE NET. A touch of a missing page is a page fault. It fetches the page there and then and goes on with the same instruction. Above IRQL 1 nobody can wait for a disk: then zeros are read and it is noted.
   Cold pages are read-only: a write shows up in the same place, is noted, and the page then stays for good. */
#ifndef PAGE8_UNIT
#define P8_PLAIN __attribute__((noinline, target("general-regs-only")))		/* runs before the floating point registers are saved */
#define PAGE8_BASE 0x803a6000u
#define PAGE8_PTE(i) (((unsigned volatile *)0xC0000000)[(PAGE8_BASE >> 12) + (i)])
#define p8_flush(i) __asm__ volatile("invlpg (%0)" : : "r"(P8_AT(i)) : "memory")
#define p8_set(i, frame, write) do { PAGE8_PTE(i) = ((PAGE8_BASE & 0x7ffff000) + ((unsigned)(frame) << 12)) | ((write) ? 0x63 : 0x61); p8_flush(i); } while (0)
#define p8_unset(i) do { PAGE8_PTE(i) = PAGE8_NOTHING; p8_flush(i); } while (0)
static __inline unsigned p8_cli(void) { unsigned f; __asm__ volatile("pushfl; popl %0; cli" : "=r"(f) : : "memory"); return f; }
static __inline void p8_sti(unsigned f) { __asm__ volatile("pushl %0; popfl" : : "r"(f) : "cc", "memory"); }
#endif
#define P8_AT(i) ((char *)(size_t)(PAGE8_BASE + ((unsigned)(i) << 12)))
enum { PAGE8_NOTHING = 0x00010002, PAGE8_PAGES = 0x1600, PAGE8_MOST = 1536 /* cold pages: 6 MB; the most on any level is 5320 KB */, PAGE8_PIECE = 16 /* pages read at a time */, PAGE8_READS = 2, PAGE8_WANTS = 64, PAGE8_LEND = 1022,
	PAGE8_CALM = 2 /* pictures: what was used that lately does not go for something only wanted */, PAGE8_SAFE = 8,
	PAGE8_RUN = 0xc00 - 0x3a6 /* physical 0xc00000: only one of the 4 MB pages of prof.c is lost for it */, PAGE8_RUN_PAGES = 900 /* 3600 KB: 1280 x 720 x 4 */ };
enum { P8_OUT, P8_COMING /* being read */, P8_HERE };
struct p8_page { unsigned short page, frame, next, prev, seen; unsigned char state, stays; };
struct p8_want { unsigned short from, to, order; unsigned char urgency, used; };
struct p8_read { volatile unsigned char done; unsigned char busy; unsigned short from, count; char *buffer; };
struct page8
{
	unsigned short number[PAGE8_PAGES];		/* of the cold page at this place, 0: not cold */
	unsigned short free[PAGE8_PAGES];		/* physical pages with nothing in them */
	struct p8_page cold[PAGE8_MOST];			/* [0]: ends of the list of those that are here, last used first */
	struct p8_want want[PAGE8_WANTS];
	unsigned short lend[PAGE8_LEND];			/* physical pages given away until the next level */
	struct p8_read read[PAGE8_READS];
};
static struct page8 *p8; int port_cold_on;
static int p8_colds, p8_frees, p8_tags_pages, p8_low /* first page of the largest section */, p8_low_now /* of the one that is loaded */, p8_ranges, p8_need_from, p8_need_to;
static int p8_no_room, p8_nevers /* the last so many cold ones */, p8_lends; static unsigned p8_offset; static unsigned short p8_picture, p8_order;
/* counted: 0 pages read, 1 reads, 2 waits, 3 us waited, 4 longest, 5 thrown out, 6 wants dropped (no room), 7 faults fetched, 8 where the last came from, 9 its address, 10 touches that got zeros (nobody could wait, or nothing belongs there), 11 from, 12 address,
   13 writes, 14 from, 15 address, 16 pages in the pool, 17 cold pages, 18 needs, 19 pages of level data moved for the run */
unsigned port_cold_stats[20];

#ifndef PAGE8_UNIT
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
__declspec(dllimport) unsigned char __stdcall KeRaiseIrqlToDpcLevel(void); __declspec(dllimport) void __fastcall KfLowerIrql(unsigned char);
__declspec(dllimport) void __stdcall HalReturnToFirmware(int);
static volatile unsigned long p8_owner; static int p8_depth;
static __inline unsigned long p8_me(void) { unsigned long t; __asm__ volatile("movl %%fs:0x28, %0" : "=r"(t)); return t; }
static void p8_lock(void)						/* only a fault in another thread can ever wait here */
{
	unsigned long me = p8_me(); unsigned f;
	for (;;) { f = p8_cli(); if (!p8_owner || p8_owner == me) { p8_owner = me; p8_depth++; p8_sti(f); return; } p8_sti(f); Sleep(1); }
}
static void p8_unlock(void) { if (!--p8_depth) p8_owner = 0; }
static unsigned p8_us(void) { unsigned a, d; __asm__ volatile("rdtsc" : "=a"(a), "=d"(d)); return (a >> 9 | d << 23) / 10 * 7; }	/* 733 MHz: 512 ticks = 0.7 us */
static void p8_disk(unsigned offset, unsigned size, char *to, volatile unsigned char *done, int waited) { cache_file_read(NONE, offset, size, to, (boolean *)done, waited != 0); }
static void p8_wait(int *sound)					/* 0: inside a page fault, where the sound code may be what was interrupted */
{
	SwitchToThread();
	if (sound && system_milliseconds() - sound_render_time() > STRUCTURE_BSP_LOAD_SOUND_IDLE_MILLISECONDS) sound_idle();
}
#endif
/* ---- the same on the PC */
static int p8_run = PAGE8_RUN_PAGES;					/* 0: no run is cut out, only single pages are given away (port_cold_window) */
#define P8_RUN_END (PAGE8_RUN + p8_run)
#define P8_IN_RUN(i) ((i) >= PAGE8_RUN && (i) < P8_RUN_END)
static void p8_front(int c) { struct p8_page *q = p8->cold; q[c].next = q[0].next; q[c].prev = 0; q[q[0].next].prev = c; q[0].next = c; }
static void p8_out_of_list(int c) { struct p8_page *q = p8->cold; q[q[c].next].prev = q[c].prev; q[q[c].prev].next = q[c].next; }
static void p8_touch(int c) { struct p8_page *q = &p8->cold[c]; q->seen = p8_picture; if (p8->cold[0].next != c) { p8_out_of_list(c); p8_front(c); } }
static void p8_evict(int c)						/* its page is free afterwards */
{
	struct p8_page *q = &p8->cold[c];
	p8_unset(q->page); p8_out_of_list(c); q->state = P8_OUT; p8->free[p8_frees++] = q->frame; port_cold_stats[5]++;
}
/* a free page, or -1. hard: somebody waits, so also what was used just now, but not what he waits for */
static int p8_frame(int hard)
{
	int c;
	if (!p8_frees)
	{
		for (c = p8->cold[0].prev; c; c = p8->cold[c].prev)
		{
			struct p8_page *q = &p8->cold[c];
			if (q->stays || (q->page >= p8_need_from && q->page < p8_need_to)) continue;
			if (!hard && (unsigned short)(p8_picture - q->seen) < PAGE8_CALM) return -1;		/* all the others are younger still */
			break;
		}
		if (!c) return -1;
		p8_evict(c);
	}
	return p8->free[--p8_frees];
}
/* what has arrived goes to its place. Only for the game's thread, where nobody holds an address in what goes out */
static void p8_take_in(int hard)
{
	int k, i;
	for (k = 0; k < PAGE8_READS; k++)
	{
		struct p8_read *r = &p8->read[k]; if (!r->busy || !r->done) continue;
		for (i = 0; i < r->count; i++)
		{
			int c = p8->number[r->from + i], frame; unsigned f; struct p8_page *q = &p8->cold[c];
			if (!c || q->state != P8_COMING) continue;
			if ((frame = p8_frame(hard || (q->page >= p8_need_from && q->page < p8_need_to))) < 0) { q->state = P8_OUT; port_cold_stats[6]++; if (q->page >= p8_need_from && q->page < p8_need_to) p8_no_room = 1; continue; }
			f = p8_cli();
			p8_set(q->page, frame, 1); memcpy(P8_AT(q->page), r->buffer + (i << 12), 4096); p8_set(q->page, frame, 0);
			q->frame = frame; q->state = P8_HERE; q->seen = p8_picture; p8_front(c); port_cold_stats[0]++;
			p8_sti(f);
		}
		r->busy = 0;
	}
}
static int p8_is_out(int i) { int c = p8->number[i]; return c && p8->cold[c].state == P8_OUT; }
/* reads the missing pages from here on, up to this one: at most one piece. What is here already in between is read along (0.1 ms, a second read costs a turn of the disk) and ignored */
static int p8_send(int from, int to, int waited)
{
	int k, i, last = from; struct p8_read *r;
	for (k = 0; k < PAGE8_READS && p8->read[k].busy; k++) ;
	if (k == PAGE8_READS) return 0;
	if (to > from + PAGE8_PIECE) to = from + PAGE8_PIECE;
	for (i = from; i < to; i++) if (p8_is_out(i)) last = i;
	r = &p8->read[k]; r->from = from; r->count = last + 1 - from; r->busy = 1; r->done = 0;
	for (i = from; i <= last; i++) if (p8_is_out(i)) p8->cold[p8->number[i]].state = P8_COMING;
	port_cold_stats[1]++;
	p8_disk(p8_offset + ((unsigned)from << 12), r->count << 12, r->buffer, &r->done, waited);
	return 1;
}
/* the most urgent of what is wanted, while no other read of ours is under way: one place stays free for somebody who has to wait */
static void p8_send_wanted(void)
{
	int k, i;
	for (k = 0; k < PAGE8_READS; k++) if (p8->read[k].busy) return;
	for (;;)
	{
		struct p8_want *best = 0;
		for (k = 0; k < PAGE8_WANTS; k++)
		{
			struct p8_want *w = &p8->want[k];
			if (w->used && (!best || w->urgency > best->urgency || (w->urgency == best->urgency && (short)(w->order - best->order) < 0))) best = w;
		}
		if (!best) return;
		for (i = best->from; i < best->to && !p8_is_out(i); i++) ;
		if (i == best->to) { best->used = 0; continue; }
		best->from = i; p8_send(i, best->to, 0); return;
	}
}
static int p8_range(void const *p, unsigned long size, int *from, int *to)	/* the pages of it; 0: none, or not in the block */
{
	size_t a = (size_t)p - PAGE8_BASE; if (!port_cold_on || !size || a >= (size_t)PAGE8_PAGES << 12) return 0;
	*from = a >> 12; *to = (a + size - 1 >> 12) + 1; if (*to > PAGE8_PAGES) *to = PAGE8_PAGES; return 1;
}
int port_cold_here(void const *p, unsigned long size)
{
	int i, to; if (p8_range(p, size, &i, &to)) for (; i < to; i++) if (p8->number[i] && p8->cold[p8->number[i]].state != P8_HERE) return 0;
	return 1;
}
void port_cold_used(void const *p, unsigned long size)
{
	int i, to, c; if (p8_range(p, size, &i, &to)) for (; i < to; i++) if ((c = p8->number[i]) && p8->cold[c].state == P8_HERE) p8_touch(c);
}
void port_cold_want(void const *p, unsigned long size, int urgency)
{
	int from, to, i, k, place = -1, c, out = 0; struct p8_want *w;
	if (!p8_range(p, size, &from, &to)) return;
	for (i = from; i < to; i++) if ((c = p8->number[i]) != 0) { if (p8->cold[c].state == P8_HERE) p8_touch(c); else if (p8->cold[c].state == P8_OUT && c <= p8_colds - p8_nevers) out = 1; }	/* what is never used is not fetched ahead */
	if (!out) return;
	urgency = urgency < 0 ? 0 : urgency > 255 ? 255 : urgency;
	for (k = 0; k < PAGE8_WANTS; k++)
	{
		w = &p8->want[k];
		if (!w->used) { if (place < 0 || p8->want[place].used) place = k; continue; }
		if (from >= w->from && from <= w->to && w->urgency == urgency) { if (to > w->to) w->to = to; return; }		/* the same again, or its continuation */
		if (place < 0 || (p8->want[place].used && w->urgency < p8->want[place].urgency)) place = k;
	}
	w = &p8->want[place];
	if (w->used) { port_cold_stats[6]++; if (w->urgency >= urgency) return; }	/* full: the least urgent goes */
	w->from = from; w->to = to; w->urgency = urgency; w->order = p8_order++; w->used = 1;
	p8_send_wanted();
}
static void p8_need(int from, int to, int fault)
{
	int i, c, missing = 0, sound = 0; unsigned t;
	port_cold_stats[18]++;
	for (i = from; i < to; i++) if ((c = p8->number[i]) != 0) { if (p8->cold[c].state == P8_HERE) p8_touch(c); else missing = 1; }
	if (!missing) return;
	p8_lock(); t = p8_us(); p8_need_from = from; p8_need_to = to; p8_no_room = 0;
	for (;;)
	{
		p8_take_in(0);
		for (missing = 0, i = to; --i >= from; ) if ((c = p8->number[i]) != 0 && p8->cold[c].state != P8_HERE) missing = 1;
		if (!missing || p8_no_room) break;		/* larger than the pool: the net fetches it page by page */
		for (i = from; i < to; i++) if (p8_is_out(i)) { if (!p8_send(i, to, 1)) break; }
		p8_wait(fault ? 0 : &sound);
	}
	p8_need_from = p8_need_to = 0; for (i = from; i < to; i++) if ((c = p8->number[i]) != 0 && p8->cold[c].state == P8_HERE) p8_touch(c);
	t = p8_us() - t; port_cold_stats[2]++; port_cold_stats[3] += t; if (t > port_cold_stats[4]) port_cold_stats[4] = t;
	p8_unlock();
}
void port_cold_need(void const *p, unsigned long size)
{
	int from, to; if (p8_range(p, size, &from, &to)) p8_need(from, to, 0);
}
void port_cold_idle(void)
{
	if (!port_cold_on) return;
	p8_picture++; p8_lock(); p8_take_in(0); p8_send_wanted(); p8_unlock();
}
long port_cold_pool(void) { return port_cold_on ? (long)port_cold_stats[16] << 12 : 0; }

static int p8_given_from, p8_given_to;
/* The level's tags are to be read: size in bytes. Afterwards the addresses in the run lead to pages at the very end of the block, which no section needs yet. 0: does not fit */
#define P8_LENT_AT(i) (PAGE8_PAGES - p8_run + (i) - PAGE8_RUN)		/* where the data of the run's addresses waits until commit */
#define P8_MARKS (p8_tags_pages > P8_RUN_END ? p8_tags_pages : P8_RUN_END)	/* while ranges are added: a bit for every 4 bytes of the tags, on unused pages above them */
#define P8_BITS(i) ((unsigned *)P8_AT(P8_MARKS) + (i) * 32)
static int p8_begin(unsigned size, unsigned offset)
{
	int i, k; port_cold_on = 0; memset(p8, 0, (char *)p8->read - (char *)p8); for (k = 0; k < PAGE8_READS; k++) p8->read[k].busy = 0;
	p8_colds = p8_frees = p8_ranges = 0; p8_tags_pages = size + 4095 >> 12; p8_offset = offset; p8_lends = p8_nevers = p8_need_from = p8_need_to = p8_given_from = p8_given_to = 0;
	for (i = 0; i < 20; i++) port_cold_stats[i] = 0;
	if (P8_MARKS + p8_tags_pages / 32 + 1 > PAGE8_PAGES - p8_run) return 0;
	for (i = 0; i < PAGE8_PAGES; i++) if (P8_IN_RUN(i)) p8_unset(i); else p8_set(i, i, 1);
	return 1;
}
static void p8_begun(void)						/* the tags are in memory, those of the run at P8_LENT_AT */
{
	int i; for (i = PAGE8_RUN; i < P8_RUN_END && i < p8_tags_pages; i++) p8_set(i, P8_LENT_AT(i), 1);
	memset(P8_BITS(0), 0, p8_tags_pages * 128);
}
static int p8_add(size_t start, unsigned long size)
{
	size_t a = start - PAGE8_BASE, e = a + size; int i, k;
	if (!p8 || port_cold_on || !size || a >= (size_t)p8_tags_pages << 12 || e > (size_t)p8_tags_pages << 12) return -1;
	a = a + 3 >> 2; e >>= 2; if (a >= e) return -1;
	for (; a < e; )
	{
		unsigned *bits; i = a >> 10; bits = P8_BITS(i);
		if (!(a & 1023) && a + 1024 <= e) { memset(bits, 255, 128); a += 1024; }
		else { for (; a < e; ) { bits[(a & 1023) >> 5] |= 1u << (a & 31); a++; if (!(a & 1023)) break; } for (k = 0; k < 32 && bits[k] == ~0u; k++) ; if (k < 32) continue; }
		if (!p8->number[i] && p8_colds + 1 < PAGE8_MOST) { p8->number[i] = ++p8_colds; p8->cold[p8_colds].page = i; }
	}
	return p8_ranges++;
}
/* of what was added before: this is never used (prog8). It gets the last numbers, so commit throws it out first, and it is never fetched ahead */
static void p8_never(size_t start, unsigned long size)
{
	size_t a = start - PAGE8_BASE, e = a + size; int i, c, d; if (!p8 || port_cold_on || a >= (size_t)p8_tags_pages << 12 || e > (size_t)p8_tags_pages << 12) return;
	for (i = a + 4095 >> 12; i < (int)(e >> 12); i++) if ((c = p8->number[i]) != 0 && c <= p8_colds - p8_nevers)
	{
		d = p8_colds - p8_nevers++; p8->cold[c].page = p8->cold[d].page; p8->number[p8->cold[c].page] = c; p8->cold[d].page = i; p8->number[i] = d;
	}
}
/* pages of the tags that hold nothing any more (model8: behind the slimmed corners): before commit. They join the pool */
static void p8_give(int from, int to) { if (!p8 || port_cold_on || from < 0 || to > p8_tags_pages || to > PAGE8_RUN || from >= to) return; p8_given_from = from; p8_given_to = to; }
/* all ranges are known and nothing of a section is loaded yet: every page that stays gets a place outside the run and below the sections. low: first page of the lowest section */
static int p8_commit(int low)
{
	int i, c, n, take, lent; if (low < p8_tags_pages) low = p8_tags_pages;
	if (p8_run && low < P8_RUN_END) return 0;
	p8_low = p8_low_now = low; p8_frees = 0;
	lent = p8_tags_pages <= PAGE8_RUN ? PAGE8_PAGES : p8_tags_pages < P8_RUN_END ? P8_LENT_AT(p8_tags_pages) : PAGE8_PAGES;		/* these hold data of the run until it is moved */
#define P8_LENT(i) ((i) >= P8_LENT_AT(PAGE8_RUN) && (i) < lent && p8_tags_pages > PAGE8_RUN)
	for (i = low; --i >= p8_tags_pages; ) if (!P8_IN_RUN(i) && !P8_LENT(i)) { p8->free[p8_frees++] = i; p8_unset(i); }		/* the gap */
	for (i = p8_given_to; --i >= p8_given_from; ) if (!p8->number[i]) { p8->free[p8_frees++] = i; p8_unset(i); }
	for (c = 1; c <= p8_colds; c++) if (!P8_IN_RUN(p8->cold[c].page)) { p8->cold[c].frame = p8->cold[c].page; p8->cold[c].state = P8_HERE; }
	for (n = 0, i = PAGE8_RUN; i < P8_RUN_END && i < p8_tags_pages; i++) if (!p8->number[i]) n++;
	port_cold_stats[19] = n; take = p8_colds;
	for (i = PAGE8_RUN; i < P8_RUN_END && i < p8_tags_pages; i++)
	{
		int to; if (p8->number[i]) { p8_unset(i); continue; }
		if (p8_frees) { to = p8->free[--p8_frees]; p8_set(to, to, 1); }
		else
		{
			while (take && p8->cold[take].state != P8_HERE) take--;
			if (!take) return 0;
			to = p8->cold[take].frame; p8->cold[take].state = P8_OUT;		/* the last added goes first */
		}
		memcpy(P8_AT(to), P8_AT(P8_LENT_AT(i)), 4096); p8_unset(to); p8_set(i, to, 1);
	}
	for (i = low; --i >= p8_tags_pages; ) if (P8_LENT(i)) { p8->free[p8_frees++] = i; p8_unset(i); }
	for (c = p8_colds; c > 0; c--) if (p8->cold[c].state == P8_HERE) { p8_set(p8->cold[c].page, p8->cold[c].frame, 0); p8_front(c); }		/* the first added is the last to go */
	for (n = p8_frees, c = 1; c <= p8_colds; c++) n += p8->cold[c].state == P8_HERE;
	port_cold_stats[16] = n; port_cold_stats[17] = p8_colds;
	if (p8_colds && n < PAGE8_SAFE * 4) return 0;
	port_cold_on = 1; return 1;
}
/* after commit: n physical pages, anywhere below the sections, that belong to somebody else until the next level. The pool pays for them, what is never used and what was added last first */
static int p8_lend(int n)
{
	int f; if (n > PAGE8_LEND || (int)port_cold_stats[16] - n < (p8_colds ? PAGE8_SAFE * 4 : 0)) return 0;
	while (p8_lends < n) { if ((f = p8_frame(1)) < 0) return 0; p8->lend[p8_lends++] = f; }
	port_cold_stats[16] -= n; return 1;
}
/* a section is to be read, from this page on: its own pages go back to it. A smaller one leaves room to the pool */
static void p8_section(int low)
{
	int i, k, c, next; if (!port_cold_on) return;
	if (low < p8_low) low = p8_low;				/* cannot be: p8_low is the lowest of all */
	if (low < p8_low_now)
	{
		for (c = p8->cold[0].next; c; c = next) { next = p8->cold[c].next; if (p8->cold[c].frame >= low && !p8->cold[c].stays) p8_evict(c); }
		for (i = k = 0; i < p8_frees; i++) if (p8->free[i] < low) p8->free[k++] = p8->free[i];
		p8_frees = k;
		for (c = p8->cold[0].next; c; c = p8->cold[c].next) if (p8->cold[c].frame >= low)			/* written to: not on the disk like this, so it moves */
		{
			char keep[4096]; int to = p8_frame(1), page = p8->cold[c].page; if (to < 0) { port_cold_stats[6]++; break; }
			memcpy(keep, P8_AT(page), 4096); p8_set(page, to, 1); memcpy(P8_AT(page), keep, 4096); p8->cold[c].frame = to;
		}
	}
	for (i = low; i < PAGE8_PAGES; i++) p8_set(i, i, 1);
	for (i = p8_low_now; i < low; i++) { p8_unset(i); p8->free[p8_frees++] = i; }
	port_cold_stats[16] += low - p8_low_now; p8_low_now = low;
}
/* a touch of a page that is not there, or a write to a cold one. Interrupts are off. 0: not ours; 1: again now; 2: fetch it first; 3: give it zeros */
P8_PLAIN static int p8_fault(size_t address, unsigned error, unsigned eip, int may_wait)
{
	int i, c; if (address - PAGE8_BASE >= (size_t)PAGE8_PAGES << 12 || !port_cold_on) return 0;
	i = address - PAGE8_BASE >> 12; 
	if (!(c = p8->number[i])) { if (error & 3) return 0; goto zeros; }	/* read past the end of the tags: harmless in the original, there was always memory */
	if (p8->cold[c].state == P8_HERE)
	{
		if (error & 2) { port_cold_stats[13]++; port_cold_stats[14] = eip; port_cold_stats[15] = (unsigned)address; p8->cold[c].stays = 1; p8_set(i, p8->cold[c].frame, 1); }
		else p8_flush(i);
		return 1;
	}
	if (may_wait) { port_cold_stats[7]++; port_cold_stats[8] = eip; port_cold_stats[9] = (unsigned)address; return 2; }
zeros:	port_cold_stats[10]++; port_cold_stats[11] = eip; port_cold_stats[12] = (unsigned)address;
	return 3;
}
/* ---- */

#ifndef PAGE8_UNIT
/* the switch, taken once at the start: O_page8 (or the mark in the file, which a tool can set):  1 on   2 page8 makes all animations cold by itself, without help of the animation code: everything comes through the net
   8 no run: only single pages, for port_cold_window. Simpler: no level data moves, nothing for the chip
   4 test: nobody gets the run; it is filled with a pattern and looked at, a page a picture */
#ifndef PAGE8_DEFAULT
#define PAGE8_DEFAULT 0
#endif
__attribute__((used)) struct { char mark[8]; volatile long on; } port_page8_mark = { "PAGE8ON", PAGE8_DEFAULT };
static int p8_how, p8_low_wanted, p8_high; static unsigned p8_flags[3], p8_old_gate, p8_zero; static volatile int p8_zeros;
static struct { int from, to; } p8_piece[3] = { { 0, PAGE8_RUN }, { PAGE8_RUN, PAGE8_RUN + PAGE8_RUN_PAGES }, { PAGE8_RUN + PAGE8_RUN_PAGES, PAGE8_PAGES } };
/* a second address for the run, good at any time: one entry in the kernel's page directory, a 4 MB page (the run begins at a multiple of 4 MB), write combining like screen memory. Nothing else is up there on a 64 MB
   console, and the kernel's way to a physical address, which the disk driver takes too, understands it */
#define PAGE8_WINDOW 0x84000000u
#define P8_WINDOW_ENTRY (((unsigned volatile *)0xC0300000)[PAGE8_WINDOW >> 22])
static __attribute__((noinline)) void p8_fetch(int i)			/* in the thread that touched it, interrupts on */
{
	unsigned char room[528]; char *at = (char *)((unsigned long)room + 15 & ~15ul); unsigned mode = 0x1f80;
	__asm__ volatile("fxsave (%0); fninit; ldmxcsr %1" : : "r"(at), "m"(mode) : "memory");
	p8_need(i, i + 1, 1);
	__asm__ volatile("fxrstor (%0)" : : "r"(at) : "memory");
}
P8_PLAIN __attribute__((used)) static int p8_trap(unsigned address, unsigned error, unsigned eip, unsigned flags)
{
	int r, i = address - PAGE8_BASE >> 12, calm = 0;
	if (!p8 || address - PAGE8_BASE >= PAGE8_PAGES << 12) return 0;
	if (PAGE8_PTE(i) & 1 && (!(error & 2) || PAGE8_PTE(i) & 2)) { p8_flush(i); return 1; }		/* there by now */
	if (flags & 0x200) { unsigned char was = KeRaiseIrqlToDpcLevel(); KfLowerIrql(was); calm = was < 2; }
	r = p8_fault(address, error, eip, calm);
	if (r == 2) { __asm__ volatile("sti"); p8_fetch(i); __asm__ volatile("cli"); return 1; }
	if (r == 3) { PAGE8_PTE(i) = p8_zero | 0x61; p8_flush(i); p8_zeros = 1; }
	return r;
}
static __attribute__((naked, used)) void p8_gate(void)
{
	/* after pushal: 32 error, 36 eip, 40 cs, 44 flags */
	__asm__ volatile("pushal\n movl %%cr2, %%edx\n cld\n pushl 44(%%esp)\n pushl 40(%%esp)\n pushl 40(%%esp)\n pushl %%edx\n call %P0\n addl $16, %%esp\n testl %%eax, %%eax\n popal\n jz 1f\n addl $4, %%esp\n iretl\n 1: jmpl *%c1\n" : : "i"(p8_trap), "i"(&p8_old_gate));
}
static unsigned p8_set_gate(unsigned to)
{
	struct __attribute__((packed)) { unsigned short limit; unsigned base; } t; volatile unsigned short *e; unsigned old, f = p8_cli();
	__asm__ volatile("sidt %0" : "=m"(t)); e = (volatile unsigned short *)(t.base + 14 * 8); old = e[0] | (unsigned)e[3] << 16; e[0] = (unsigned short)to; e[3] = (unsigned short)(to >> 16); p8_sti(f); return old;
}
static void p8_stop(char const *why)					/* a level this cannot work with, while the chip already draws into the run: nothing to fall back to */
{
	port_log("page8: STOP, %s (tags %d pages, lowest section page %d, cold %d)", why, p8_tags_pages, p8_low_wanted, p8_colds); port_pace6_direct = 1; port_large_off(); HalReturnToFirmware(1);
}
/* In place of the one block of 22 MB (physical_memory_map.c), before Direct3D starts: three that lie side by side, the middle one for the chip. 0: switched off; else the address of the first, also when the rest
   was refused (then it is as good as one block, nothing is ever taken out of it) */
void *port_cold_start(void)
{
	int k, i; char *m; void *first = 0; if (!(p8_how = port_opt[O_page8] | port_page8_mark.on)) return 0;
	port_opt[O_page8] = p8_how; if (p8_how & 8) { p8_run = 0; p8_piece[0].to = PAGE8_PAGES; p8_piece[1].to = p8_piece[1].from; p8_piece[2].from = p8_piece[2].to; }
	for (k = 0; k < 3; k++)
	{
		void *got; if (p8_piece[k].from == p8_piece[k].to) continue;
		got = XPhysicalAlloc((p8_piece[k].to - p8_piece[k].from) << 12, (PAGE8_BASE & 0x7fffffff) + (p8_piece[k].from << 12), 0, PAGE_READWRITE);
		if (!k) first = got;
		if (got != P8_AT(p8_piece[k].from)) { first = 0; goto no; }		/* the caller reports it */
	}
	for (k = 0; k < 3; k++)
	{
		if (p8_piece[k].from == p8_piece[k].to) continue;
		p8_flags[k] = PAGE8_PTE(p8_piece[k].from) & 0xd9f;
		for (i = p8_piece[k].from; i < p8_piece[k].to; i++) if (((PAGE8_PTE(i) ^ (PAGE8_BASE & 0x7fffffff) + (i << 12)) & ~0x60u) != (p8_flags[k] | (i == p8_piece[k].to - 1 ? 0x200 : 0))) goto no;
		if (p8_flags[k] != 3) goto no;
	}
	if (P8_WINDOW_ENTRY & 1) goto no;
	if (!(p8 = MmAllocateContiguousMemoryEx(sizeof *p8, 0, 0x3ffb000, 0x1000, 4)) || !(m = MmAllocateContiguousMemoryEx((PAGE8_READS * PAGE8_PIECE + 1) << 12, 0, 0x3ffb000, 0x1000, 4))) goto no;
	memset(p8, 0, sizeof *p8); memset(m, 0, (PAGE8_READS * PAGE8_PIECE + 1) << 12);
	for (k = 0; k < PAGE8_READS; k++) p8->read[k].buffer = m + (k * PAGE8_PIECE << 12);
	p8_zero = (unsigned)(m + (PAGE8_READS * PAGE8_PIECE << 12)) & 0x7fffffff;
	for (i = 0; i < p8_run << 10; i++) ((unsigned *)P8_AT(PAGE8_RUN))[i] = p8_how & 4 ? i * 0x9e3779b1u : 0;
	__asm__ volatile("wbinvd");							/* from here on nobody touches the run through its cached addresses */
	if (p8_run) P8_WINDOW_ENTRY = (PAGE8_BASE & 0x7fffffff) + (PAGE8_RUN << 12) | 0xeb;
	p8_old_gate = p8_set_gate((unsigned)p8_gate); port_log("page8: on (%d), run of %u KB at physical %08x", p8_how, p8_run * 4, (PAGE8_BASE & 0x7fffffff) + (PAGE8_RUN << 12));
	return first;
no:	port_log("page8: REFUSED at block %d, page entry %08x", k, k < 3 ? PAGE8_PTE(p8_piece[k].from) : 0); p8 = 0; p8_how = 0; port_opt[O_page8] = 0;
	return first;
}
/* Gap-free memory for the chip, from the start of the program to its end. Returned: where the processor and the disk find it; *physical: where the chip does. NOT the usual address | 0x80000000: level data has those */
void *port_cold_run(unsigned long *size, unsigned long *physical)
{
	*physical = (PAGE8_BASE & 0x7fffffff) + (PAGE8_RUN << 12);
	*size = p8 && !(p8_how & 4) ? p8_run << 12 : 0; return *size ? (void *)PAGE8_WINDOW : 0;
}
/* Memory made of single pages: the caller's own part first (whole pages, gap-free or not, from the start), then pages out of the level block. One address for the whole life of the program, ordinary cached memory; the
   disk and the sound chip's library find the physical pages through the page table as ever. The second part is there only between the end of scenario_tags_load and scenario_tags_unload (sound_cache_close comes first),
   and holds nothing of worth at the start of each level. At the start of the program, once. 0: there is none */
#define PAGE8_WINDOW2 0x84400000u
#define P8_WINDOW2_ENTRY (((unsigned volatile *)0xC0300000)[PAGE8_WINDOW2 >> 22])
static unsigned *p8_table; static int p8_table_own, p8_table_lent;
void *port_cold_window(void const *own, unsigned long own_size, unsigned long size)
{
	int i, all = size + 4095 >> 12; p8_table_own = own_size >> 12; if (!p8 || p8_table || all > 1024 || p8_table_own > all || all - p8_table_own > PAGE8_LEND || P8_WINDOW2_ENTRY & 1) return 0;
	if (!(p8_table = MmAllocateContiguousMemoryEx(4096, 0, 0x3ffb000, 0x1000, 4))) return 0;
	memset(p8_table, 0, 4096); p8_table_lent = all - p8_table_own;
	for (i = 0; i < p8_table_own; i++) p8_table[i] = (((unsigned volatile *)0xC0000000)[((unsigned)own >> 12) + i] & 0xfffff000) | 0x63;
	P8_WINDOW2_ENTRY = (unsigned)p8_table & 0x7ffffff | 0x63; return (void *)PAGE8_WINDOW2;
}
static void p8_window_pages(int there)
{
	int i; if (!p8_table) return;
	for (i = 0; i < p8_table_lent; i++)
	{
		p8_table[p8_table_own + i] = there ? (PAGE8_BASE & 0x7fffffff) + ((unsigned)p8->lend[i] << 12) | 0x63 : 0; __asm__ volatile("invlpg (%0)" : : "r"(PAGE8_WINDOW2 + (p8_table_own + i << 12)) : "memory");
	}
}
/* before another program starts, after the large pages are off: every page entry as the kernel made it */
void port_cold_end(void)
{
	int k, i; unsigned f; if (!p8) return;
	f = p8_cli(); port_cold_on = 0;
	for (k = 0; k < 3; k++) for (i = p8_piece[k].from; i < p8_piece[k].to; i++) { PAGE8_PTE(i) = (PAGE8_BASE & 0x7fffffff) + (i << 12) | p8_flags[k] | 0x60 | (i == p8_piece[k].to - 1 ? 0x200 : 0); p8_flush(i); }
	P8_WINDOW_ENTRY = 0; P8_WINDOW2_ENTRY = 0; __asm__ volatile("movl %%cr3, %%eax; movl %%eax, %%cr3" : : : "eax", "memory");
	p8_set_gate(p8_old_gate); p8 = 0; p8_sti(f);
}
/* prof.c: must these 4 MB stay in small pages? */
int port_cold_slot(int slot)
{
	int i, from = (slot << 10) - ((PAGE8_BASE & 0x7fffffff) >> 12), to = from + 1024; if (!p8) return 0;
	if (from < 0) from = 0; if (to > PAGE8_PAGES) to = PAGE8_PAGES;
	for (i = from; i < to; i++) if (P8_IN_RUN(i) || p8->number[i] || (i >= p8_low_wanted && i < p8_high)) return 1;
	return 0;
}
static void p8_look_at_run(void)				/* test: is the pattern still there? Read through the window */
{
	static int at; int i, bad = 0; unsigned *w = (unsigned *)(PAGE8_WINDOW + (at << 12));
	for (i = 0; i < 1024; i++) if (w[i] != (unsigned)(at * 1024 + i) * 0x9e3779b1u) bad++;
	if (bad) port_log("page8: page %d of the run was written to, %d words", at, bad);
	at = (at + 1) % PAGE8_RUN_PAGES;
}
/* once a picture, from port_frame_end */
void port_cold_picture(void)
{
	static unsigned seen; int c; if (!p8) return;
	if (p8_how & 4 && port_cold_on && p8_run) p8_look_at_run();
	if (p8_zeros)
	{
		unsigned f = p8_cli();						/* the zeros only stood in for this picture */
		for (c = 1; c <= p8_colds; c++) if (p8->cold[c].state != P8_HERE && PAGE8_PTE(p8->cold[c].page) & 1) p8_unset(p8->cold[c].page);
		p8_zeros = 0; p8_sti(f);
	}
	if (seen != port_cold_stats[10] + port_cold_stats[13]) { seen = port_cold_stats[10] + port_cold_stats[13]; if (seen) port_log("page8: %u reads got zeros, last %08x at %08x; %u writes, last %08x at %08x", port_cold_stats[10], port_cold_stats[12], port_cold_stats[11], port_cold_stats[13], port_cold_stats[15], port_cold_stats[14]); }
	port_cold_idle();
}
int port_cold_add(void const *start, unsigned long size) { return p8 ? p8_add((size_t)start, size) : -1; }
void port_cold_give(void const *start, unsigned long size) { if (size) p8_give((unsigned)start - PAGE8_BASE + 4095 >> 12, (unsigned)start - PAGE8_BASE + size >> 12); }
void port_cold_never(void const *start, unsigned long size) { p8_never((unsigned)start, size); }
void port_cold_commit(void)
{
	if (!p8 || port_cold_on) return;
	if (!p8_commit(p8_low_wanted)) p8_stop("not enough room");
	if (p8_table) { if (!p8_lend(p8_table_lent)) p8_stop("not enough pages to give away"); p8_window_pages(1); }
	port_log("page8: %d pages cold in %d ranges, pool %u, %u moved for the run", p8_colds, p8_ranges, port_cold_stats[16], port_cold_stats[19]);
}
/* the hooks in scenario_tags_load and scenario_structure_bsp_load */
static boolean p8_load_tags(unsigned offset, unsigned size)
{
	volatile boolean done[3] = { TRUE, TRUE, TRUE }; int k; if (!p8) return FALSE;
	p8_window_pages(0); port_large_pause();							/* the second page directory knows the block as large pages */
	if (offset & 511 || !p8_begin(size, offset)) p8_stop("tags too large");
	for (k = 0; k < 3; k++)
	{
		unsigned from = p8_piece[k].from << 12, to = p8_piece[k].to << 12; if (to > size) to = size; if (from >= to) continue;
		cache_file_read(NONE, offset + from, to - from, P8_AT(k == 1 ? P8_LENT_AT(PAGE8_RUN) : p8_piece[k].from), (boolean *)&done[k], TRUE);
	}
	while (!done[0] || !done[1] || !done[2]) SwitchToThread();
	p8_begun(); if (size & 4095) memset(P8_AT(0) + size, TAG_CACHE_GARBAGE_FILL_BYTE, 4096 - (size & 4095));
	return TRUE;
}
static void p8_tags_loaded(struct cache_file_tags_header *tags, struct scenario *scenario)
{
	long i, k; if (!p8) return;
	for (i = 0; p8_run && i < tags->vertex_buffer_count; i++)
	{
		unsigned at = (tags->vertex_buffers[i].Data & 0x7ffffff) - (PAGE8_BASE & 0x7fffffff);		/* a buffer has at most 65535 corners of 32 bytes */
		if (at + 0x200000 > PAGE8_RUN << 12 && at < P8_RUN_END << 12) p8_stop("corners of models in the run");
	}
	p8_low_wanted = PAGE8_PAGES; p8_high = 0;
	for (i = 0; i < scenario->structure_bsp_references.count; i++)
	{
		int page = (unsigned)TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, i, struct scenario_structure_bsp_reference)->address - PAGE8_BASE >> 12;
		if (page < p8_low_wanted) p8_low_wanted = page; if (page > p8_high) p8_high = page;
	}
	if (p8_how & 2) for (i = 0; i < tags->tag_count; i++) if (tags->tag_instances[i].group_tag == ANIMATION_GRAPH_TAG)
	{
		struct animation_graph *graph = tags->tag_instances[i].base_address;
		for (k = 0; k < graph->animations.count; k++)
		{
			struct animation *a = TAG_BLOCK_GET_ELEMENT(&graph->animations, k, struct animation);
			port_cold_add(a->data.address, a->data.size); port_cold_add(a->default_data.address, a->default_data.size); port_cold_add(a->frame_info.address, a->frame_info.size);
		}
	}
	/* model8: port_cold_give(port_slim8_at, port_slim8_size) goes here; anim8: your port_cold_add calls; prog8: after them port_cold_never for its frames */
	port_cold_commit();
}
#endif
