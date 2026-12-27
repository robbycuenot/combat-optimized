/* A checkpoint without a stop. The game writes its whole state (3,428,352 bytes) to z:\savegame.bin and waits for the disk: 120 ms at 28 MB/s, in the original game too.
   Here the state is made read-only instead (4 KB pages, in the page table) and a thread writes it to the disk while the game plays on. The first time the game changes a page
   that is not on the disk yet, the page fault puts a copy of it aside: what is written is the state of the one moment of the checkpoint, to the bit.
   About 240 of the 837 pages change while that lasts, nearly all in the first step. The copies lie in texture cache memory, borrowed for that time from the textures that
   were not used for longest (at least 60 pictures). No room left for a copy (never seen): the save is thrown away and made again
   the old way after the next picture. Included by prof.c; the part between the marks is also run on the PC (agents/pace6.unit.c). */
#define P6_BASE 0x80061000u                                                       /* not in an enum: those are signed here */
enum { P6_SIZE = 0x345000, P6_PAGES = P6_SIZE >> 12, P6_LOANS = 4, P6_LOAN = 72, P6_ROOM = P6_LOANS * P6_LOAN /* copies: 1152 KB */,
	P6_PIECE = 32 /* pages for the disk at a time: a texture never waits longer than for one piece */, P6_BOUNCE = 16 };
#ifndef PACE6_UNIT
#define P6_PTE(i) (((u32 volatile *)0xC0000000)[(P6_BASE >> 12) + (i)])
#define P6_LIVE(i) ((u8 *)(P6_BASE + ((i) << 12)))
static inline void p6_flush(int i) { __asm__ volatile("invlpg (%0)" : : "r"(P6_LIVE(i)) : "memory"); }
static inline void p6_lock(int i) { P6_PTE(i) &= ~2u; p6_flush(i); }
static inline void p6_unlock(int i) { P6_PTE(i) |= 2; p6_flush(i); }
static inline u32 p6_cli(void) { u32 f; __asm__ volatile("pushfl; popl %0; cli" : "=r"(f) : : "memory"); return f; }
static inline void p6_sti(u32 f) { __asm__ volatile("pushl %0; popfl" : : "r"(f) : "cc", "memory"); }
int EXP WriteFile(void *, void const *, u32, u32 *, void *); u32 EXP SetFilePointer(void *, long, long *, u32); void *EXP CreateEventA(void *, int, int, char const *); int EXP SetEvent(void *);
u32 EXP WaitForSingleObject(void *, u32); void *EXP CreateThread(void *, u32, u32 (EXP *)(void *), void *, u32, u32 *); int EXP SetThreadPriority(void *, int); void EXP Sleep(u32);
static void *p6_file; static int p6_polite; long port_disk_reads(void); extern volatile int port_pace6_busy; static volatile int p6_hurry;
/* The disk takes the next piece of a file it is writing before a read elsewhere: a 3 KB texture waited 122 ms for the whole save. So nothing is written while the game reads,
   at most 150 ms a save, and not when the game itself waits for the save */
static void p6_after_reads(void) { while (port_pace6_busy && !p6_hurry && p6_polite > 0 && port_disk_reads() > 0) { p6_polite--; Sleep(1); } }
static int p6_put(int page, void const *from, int pages) { u32 n = 0; p6_after_reads(); return SetFilePointer(p6_file, page << 12, 0, 0) != 0xffffffff && WriteFile(p6_file, from, pages << 12, &n, 0) && n == (u32)pages << 12; }
#endif
/* ---- the same on the PC */
enum { P6_DONE, P6_HELD /* read-only, still as it was */, P6_COPIED, P6_LOST };
static volatile u8 p6_page[P6_PAGES]; static unsigned short p6_at[P6_PAGES], p6_free[P6_ROOM]; static volatile int p6_free_n, p6_torn; static int p6_failed, p6_least; static u8 *p6_loan[2 * P6_LOANS], *p6_bounce;                /* each holds P6_LOAN / 2 pages */
#define P6_COPY(k) (p6_loan[(k) / (P6_LOAN / 2)] + ((k) % (P6_LOAN / 2) << 12))
/* out of texture memory, which no cache keeps: 16 bytes at a time */
static void p6_fetch(u8 *to, u8 const *from) { int i; for (i = 0; i < 4096; i += 64) __asm__ volatile("movaps (%0), %%xmm0; movaps 16(%0), %%xmm1; movaps 32(%0), %%xmm2; movaps 48(%0), %%xmm3; movaps %%xmm0, (%1); movaps %%xmm1, 16(%1); movaps %%xmm2, 32(%1); movaps %%xmm3, 48(%1)" : : "r"(from + i), "r"(to + i) : "memory", "xmm0", "xmm1", "xmm2", "xmm3"); }
/* a write to a read-only page, interrupts off. No SSE in here: it may interrupt anything. 0: not ours */
__attribute__((used, noinline, target("general-regs-only"))) static int p6_fault(u32 address, u32 error)
{
	int i; if (address - P6_BASE >= P6_SIZE || (error & 3) != 3) return 0;
	i = (address - P6_BASE) >> 12;
	if (p6_page[i] == P6_HELD)
	{
		if (p6_free_n) { int k = p6_free[--p6_free_n]; if (p6_free_n < p6_least) p6_least = p6_free_n; memcpy(P6_COPY(k), P6_LIVE(i), 4096); p6_at[i] = k; p6_page[i] = P6_COPIED; }
		else { p6_page[i] = P6_LOST; p6_torn = 1; }
		p6_unlock(i); return 1;
	}
#ifndef PACE6_UNIT
	if (!(P6_PTE(i) & 2)) return 0;
	p6_flush(i);                                                                 /* writable by now, the processor only remembered it otherwise */
#endif
	return 1;
}
static void p6_begin(void) { int i; for (i = 0; i < P6_ROOM; i++) p6_free[i] = P6_ROOM - 1 - i; p6_free_n = p6_least = P6_ROOM; p6_torn = p6_failed = 0; for (i = 0; i < P6_PAGES; i++) { p6_page[i] = P6_HELD; p6_lock(i); } }
static void p6_write_all(void)
{
	int i, k, n; u32 f;
	for (i = 0; i < P6_PAGES && !p6_torn && !p6_failed; i += n)
	{
		for (n = 0; n < P6_PIECE && i + n < P6_PAGES && p6_page[i + n] == P6_HELD; n++) ;
		if (n >= 8 || i + n == P6_PAGES)
		{	/* untouched so far: from where it lies. A page the game changes meanwhile has its copy by then, and the piece is written once more */
			if (!p6_put(i, P6_LIVE(i), n)) { p6_failed = 1; break; }
			f = p6_cli(); for (k = 0; k < n && p6_page[i + k] == P6_HELD; k++) ;
			if (k == n) for (k = 0; k < n; k++) { p6_page[i + k] = P6_DONE; p6_unlock(i + k); } else k = 0;
			p6_sti(f); if (k) continue;
		}
		else
		{	/* up to the next 8 untouched ones */
			int calm = 0; for (; n < P6_BOUNCE && i + n < P6_PAGES && calm < 8; n++) calm = p6_page[i + n] == P6_HELD ? calm + 1 : 0;
			if (calm == 8 && n > 8) n -= 8;
		}
		if (n > P6_BOUNCE) n = P6_BOUNCE;
		for (k = 0; k < n; k++)
		{
			int got = p6_page[i + k] == P6_COPIED; if (got) p6_fetch(p6_bounce + (k << 12), P6_COPY(p6_at[i + k]));    /* it stays as it is */
			f = p6_cli();
			if (p6_page[i + k] == P6_HELD) { memcpy(p6_bounce + (k << 12), P6_LIVE(i + k), 4096); p6_unlock(i + k); }
			else if (p6_page[i + k] == P6_COPIED) { if (!got) { p6_sti(f); k--; continue; } p6_free[p6_free_n++] = p6_at[i + k]; }
			p6_page[i + k] = P6_DONE; p6_sti(f);
		}
		if (!p6_torn && !p6_put(i, p6_bounce, n)) p6_failed = 1;
	}
	f = p6_cli(); for (i = 0; i < P6_PAGES; i++) { if (p6_page[i] == P6_HELD) p6_unlock(i); p6_page[i] = P6_DONE; } p6_sti(f);
}
/* ---- */
#ifndef PACE6_UNIT
int port_texture_loan(u8 **, int, u32); int port_loan9(u8 **, int, u32);
static int p6_borrow(void)
{
	int i; if (port_opt[O_disk9_room]) return port_loan9(p6_loan, P6_LOANS, P6_LOAN << 12);
	if (!port_texture_loan(p6_loan, P6_LOANS, P6_LOAN << 12)) return 0;
	for (i = P6_LOANS - 1; i >= 0; i--) { p6_loan[2 * i + 1] = p6_loan[i] + (P6_LOAN / 2 << 12); p6_loan[2 * i] = p6_loan[i]; }
	return 1;
}
void port_texture_loan_end(void); static int p6_loaned; volatile int port_pace6_busy; int port_pace6_lost /* the checkpoint on the disk is no good */, port_pace6_keep, port_pace6_direct; u32 port_pace6_saves[8];     /* saves in the background, refused, made again, written wrong, fewest places left, cr0, ms of the last one, waits */
static void *p6_event; static u32 p6_old_gate; static u32 p6_started;
static __attribute__((naked, used)) void p6_gate(void)
{
	__asm__ volatile("pushal\n movl 32(%%esp), %%eax\n movl %%cr2, %%edx\n cld\n pushl %%eax\n pushl %%edx\n call %P0\n addl $8, %%esp\n testl %%eax, %%eax\n popal\n jz 1f\n addl $4, %%esp\n iretl\n 1: jmpl *%c1\n" : : "i"(p6_fault), "i"(&p6_old_gate));
}
static u32 p6_set_gate(u32 to)                                                   /* interrupts are off */
{
	struct __attribute__((packed)) { unsigned short limit; u32 base; } t; volatile unsigned short *e; u32 old;
	__asm__ volatile("sidt %0" : "=m"(t)); e = (volatile unsigned short *)(t.base + 14 * 8); old = e[0] | (u32)e[3] << 16; e[0] = (unsigned short)to; e[3] = (unsigned short)(to >> 16); return old;
}
/* lines for the log, kept until the thread has time: a line and its flush cost the game 10 to 50 ms */
static volatile int p6_all;                                                    /* now, all of them */
static char p6_text[4096]; static volatile u32 p6_text_in, p6_text_out; void port_log_write(char const *, int);
static void p6_lines(void)
{
	char b[512]; int n; u32 f;
	/* disk9_quiet 2: each line written through and flushed holds up every read behind it. So lines are collected for 3 s and then wait (2 s at most) until the game reads nothing.
	   A checkpoint does not wait for them, and a crash writes them first (port_pace6_rest) */
	if (port_opt[O_disk9_quiet] & 2) for (n = 0; n < 500 && !port_pace6_busy && !port_pace6_direct && !p6_all && p6_text_in - p6_text_out < 3072 && (n < 300 || port_disk_reads() > 0); n++) Sleep(10);
	if (port_opt[O_disk9_quiet] & 2 && port_pace6_busy) { SetEvent(p6_event); return; }
	for (;;)
	{
		f = p6_cli(); for (n = 0; n < (int)sizeof b && p6_text_out != p6_text_in; ) b[n++] = p6_text[p6_text_out++ & 4095];
		p6_sti(f); if (!n) return; port_log_write(b, n);
	}
}
static u32 EXP p6_thread(void *unused)
{
	for (;;)
	{
		WaitForSingleObject(p6_event, 0xffffffff);
		if (port_pace6_busy)
		{
			u32 f; p6_polite = 150; p6_write_all();
			f = p6_cli(); p6_set_gate(p6_old_gate); p6_sti(f);
			port_pace6_saves[4] = p6_least; port_pace6_saves[6] = (tsc() - p6_started) / MHZ / 1000; port_pace6_note(PACE6_BEHIND, p6_started, P6_SIZE); port_pace6_busy = 0;
		}
		p6_lines();
	}
}
static int p6_worker(void)
{
	void *h; if (p6_event) return 1;
	if (!(p6_event = CreateEventA(0, 0, 0, 0))) return 0;
	if (!(h = CreateThread(0, 16384, p6_thread, 0, 0, 0))) { p6_event = 0; return 0; }
	SetThreadPriority(h, 2); return 1;                                           /* it nearly always waits for the disk; when a piece is there the next must follow at once */
}
int port_pace6_line(char const *s, int n)                                        /* 0: write it yourself */
{
	u32 f; int i, ok; if (port_pace6_direct || !p6_worker()) return 0;
	f = p6_cli(); ok = n <= 4096 - (int)(p6_text_in - p6_text_out); if (ok) for (i = 0; i < n; i++) p6_text[p6_text_in++ & 4095] = s[i];
	p6_sti(f); if (ok) SetEvent(p6_event); return ok;
}
/* the state as it is now goes to the start of this file. 0: not possible here, do it the old way */
int port_pace6_save(void *file, void *state, unsigned size)
{
	u32 cr0, f; int i;
	if (port_pace6_busy || (u32)state != P6_BASE || size != P6_SIZE) goto no;
	__asm__ volatile("movl %%cr0, %0" : "=r"(cr0)); port_pace6_saves[5] = cr0;
	if (!(cr0 & 0x10000)) goto no;                                               /* the kernel lets itself write to read-only pages: nothing would be noticed */
	if (port_large_on && port_large_dir[P6_BASE >> 22] & 0x80) goto no;
	for (i = 0; i < P6_PAGES; i++) if ((P6_PTE(i) & 3) != 3) goto no;
	if (!p6_worker() || !(p6_bounce || (p6_bounce = MmAllocateContiguousMemoryEx(P6_BOUNCE << 12, 0, 0xffffffff, 4096, 4)))) goto no;
	if (!p6_borrow()) goto no;
	p6_loaned = 1;
	p6_file = file; p6_started = tsc();
	f = p6_cli(); __asm__ volatile("sfence"); p6_old_gate = p6_set_gate((u32)p6_gate); p6_begin(); port_pace6_busy = 1; p6_sti(f);
	SetEvent(p6_event); port_pace6_saves[0]++; return 1;
no:	port_pace6_saves[1]++; return 0;
}
/* until the save is on the disk: before the state is read back, replaced or cleared (the disk writes to memory without asking the page table), and before the page fault gate changes hands */
void port_pace6_finish(void)
{
	u32 t = tsc(); int i;
	if (port_pace6_busy) { port_pace6_saves[7]++; p6_hurry = 1; for (i = 0; port_pace6_busy && i < 30000; i++) Sleep(1); port_pace6_note(PACE6_WAIT, t, P6_SIZE); }
	p6_hurry = 0;
	if (p6_torn || p6_failed)
	{
		port_pace6_saves[p6_torn ? 2 : 3]++; p6_torn = p6_failed = 0; t = tsc();
		if (!p6_put(0, P6_LIVE(0), P6_PAGES)) { port_pace6_lost = 1; port_log("checkpoint: could not write the saved game"); }
		port_pace6_note(PACE6_SAVE, t, P6_SIZE);
	}
	if (p6_loaned && !port_pace6_busy && !port_pace6_direct) { p6_loaned = 0; port_texture_loan_end(); }
}
void port_pace6_end_all(void) { p6_all = 1; port_pace6_finish(); if (p6_text_in != p6_text_out) p6_lines(); p6_all = 0; }
/* a crash: what was not written yet, before the report itself */
void port_pace6_rest(void) { char b[512]; int n; u32 f; if (!(port_opt[O_disk9_quiet] & 2)) return; for (;;) { f = p6_cli(); for (n = 0; n < (int)sizeof b && p6_text_out != p6_text_in; ) b[n++] = p6_text[p6_text_out++ & 4095]; p6_sti(f); if (!n) return; port_log_write(b, n); } }
#endif
