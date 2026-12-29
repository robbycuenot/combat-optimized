/* A checkpoint without a stop. The game writes its whole state (3,428,352 bytes) to z:\savegame.bin and waits for the disk: 120 ms at 28
   MB/s, in the original game too. Here the state is made read-only instead (4 KB pages, in the page table) and a thread writes it to the
   disk while the game plays on. The first time the game changes a page that is not on the disk yet, the page fault puts a copy of it aside:
   what is written is the state of the one moment of the checkpoint, to the bit. About 240 of the 837 pages change while that lasts, nearly
   all in the first step. The copies lie in texture cache memory, borrowed for that time from the textures that were not used for longest
   (at least 60 pictures). No room left for a copy (never seen): the save is thrown away and made again the old way after the next picture.
   Included by frame.c; the part between the marks is also run on the PC (an offline check that is not in the repository). */
#define CHECKPOINT_BASE 0x80061000u /* not in an enum: those are signed here */
enum {
	CHECKPOINT_SIZE = 0x345000,
	CHECKPOINT_PAGES = CHECKPOINT_SIZE >> 12,
	CHECKPOINT_LOANS = 4,
	CHECKPOINT_LOAN = 72,
	CHECKPOINT_ROOM = CHECKPOINT_LOANS * CHECKPOINT_LOAN, /* copies: 1152 KB */
	CHECKPOINT_PIECE = 32, /* pages for the disk at a time: a texture never waits longer than for one piece */
	CHECKPOINT_BOUNCE = 16
};
#ifndef STALL_UNIT
#define CHECKPOINT_PTE(i) (PAGE_TABLES[(CHECKPOINT_BASE >> 12) + (i)])
#define CHECKPOINT_LIVE(i) ((u8 *)(CHECKPOINT_BASE + ((i) << 12)))
static inline void checkpoint_flush(int i) { __asm__ volatile("invlpg (%0)" : : "r"(CHECKPOINT_LIVE(i)) : "memory"); }
static inline void checkpoint_lock(int i)
{
	CHECKPOINT_PTE(i) &= ~2u;
	checkpoint_flush(i);
}
static inline void checkpoint_unlock(int i)
{
	CHECKPOINT_PTE(i) |= 2;
	checkpoint_flush(i);
}
int EXP WriteFile(void *, void const *, u32, u32 *, void *);
u32 EXP SetFilePointer(void *, long, long *, u32);
void *EXP CreateEventA(void *, int, int, char const *);
int EXP SetEvent(void *);
u32 EXP WaitForSingleObject(void *, u32);
void *EXP CreateThread(void *, u32, u32(EXP *)(void *), void *, u32, u32 *);
int EXP SetThreadPriority(void *, int);
void EXP Sleep(u32);
static void *checkpoint_file;
static int checkpoint_polite;
long port_disk_reads(void);
extern volatile int port_stall_busy;
static volatile int checkpoint_hurry;
/* The disk takes the next piece of a file it is writing before a read elsewhere: a 3 KB texture waited 122 ms for the whole save. So
   nothing is written while the game reads, at most 150 ms a save, and not when the game itself waits for the save */
static void checkpoint_after_reads(void)
{
	while (port_stall_busy && !checkpoint_hurry && checkpoint_polite > 0 && port_disk_reads() > 0)
	{
		checkpoint_polite--;
		Sleep(1);
	}
}
static int checkpoint_put(int page, void const *from, int pages)
{
	u32 n = 0;
	checkpoint_after_reads();
	return SetFilePointer(checkpoint_file, page << 12, 0, 0) != 0xffffffff && WriteFile(checkpoint_file, from, pages << 12, &n, 0) &&
		n == (u32)pages << 12;
}
#endif
/* ---- the same on the PC */
enum {
	CHECKPOINT_DONE,
	CHECKPOINT_HELD, /* read-only, still as it was */
	CHECKPOINT_COPIED,
	CHECKPOINT_LOST
};
static volatile u8 checkpoint_page[CHECKPOINT_PAGES];
static unsigned short checkpoint_at[CHECKPOINT_PAGES], checkpoint_free[CHECKPOINT_ROOM];
static volatile int checkpoint_free_n, checkpoint_torn;
static int checkpoint_failed, checkpoint_least;
static u8 *checkpoint_loan[2 * CHECKPOINT_LOANS], *checkpoint_bounce; /* each holds CHECKPOINT_LOAN / 2 pages */
#define CHECKPOINT_COPY(k) (checkpoint_loan[(k) / (CHECKPOINT_LOAN / 2)] + ((k) % (CHECKPOINT_LOAN / 2) << 12))
/* out of texture memory, which no cache keeps: 16 bytes at a time */
static void checkpoint_fetch(u8 *to, u8 const *from)
{
	int i;
	for (i = 0; i < 4096; i += 64)
		__asm__ volatile(
			"movaps (%0), %%xmm0; movaps 16(%0), %%xmm1; movaps 32(%0), %%xmm2; movaps 48(%0), %%xmm3; movaps %%xmm0, (%1); movaps %%xmm1, 16(%1); movaps %%xmm2, 32(%1); movaps %%xmm3, 48(%1)"
			:
			: "r"(from + i), "r"(to + i)
			: "memory", "xmm0", "xmm1", "xmm2", "xmm3");
}
/* a write to a read-only page, interrupts off. No SSE in here: it may interrupt anything. 0: not ours */
__attribute__((used, noinline, target("general-regs-only"))) static int checkpoint_fault(u32 address, u32 error)
{
	int i;
	if (address - CHECKPOINT_BASE >= CHECKPOINT_SIZE || (error & 3) != 3) return 0;
	i = (address - CHECKPOINT_BASE) >> 12;
	if (checkpoint_page[i] == CHECKPOINT_HELD)
	{
		if (checkpoint_free_n)
		{
			int k = checkpoint_free[--checkpoint_free_n];
			if (checkpoint_free_n < checkpoint_least) checkpoint_least = checkpoint_free_n;
			memcpy(CHECKPOINT_COPY(k), CHECKPOINT_LIVE(i), 4096);
			checkpoint_at[i] = k;
			checkpoint_page[i] = CHECKPOINT_COPIED;
		}
		else
		{
			checkpoint_page[i] = CHECKPOINT_LOST;
			checkpoint_torn = 1;
		}
		checkpoint_unlock(i);
		return 1;
	}
#ifndef STALL_UNIT
	if (!(CHECKPOINT_PTE(i) & 2)) return 0;
	checkpoint_flush(i); /* writable by now, the processor only remembered it otherwise */
#endif
	return 1;
}
static void checkpoint_begin(void)
{
	int i;
	for (i = 0; i < CHECKPOINT_ROOM; i++) checkpoint_free[i] = CHECKPOINT_ROOM - 1 - i;
	checkpoint_free_n = checkpoint_least = CHECKPOINT_ROOM;
	checkpoint_torn = checkpoint_failed = 0;
	for (i = 0; i < CHECKPOINT_PAGES; i++)
	{
		checkpoint_page[i] = CHECKPOINT_HELD;
		checkpoint_lock(i);
	}
}
static void checkpoint_write_all(void)
{
	int i, k, n;
	u32 f;
	for (i = 0; i < CHECKPOINT_PAGES && !checkpoint_torn && !checkpoint_failed; i += n)
	{
		for (n = 0; n < CHECKPOINT_PIECE && i + n < CHECKPOINT_PAGES && checkpoint_page[i + n] == CHECKPOINT_HELD; n++);
		if (n >= 8 || i + n == CHECKPOINT_PAGES)
		{ /* untouched so far: from where it lies. A page the game changes meanwhile has its copy by then, and the piece is written once
			 more */
			if (!checkpoint_put(i, CHECKPOINT_LIVE(i), n))
			{
				checkpoint_failed = 1;
				break;
			}
			f = interrupts_off();
			for (k = 0; k < n && checkpoint_page[i + k] == CHECKPOINT_HELD; k++);
			if (k == n)
				for (k = 0; k < n; k++)
				{
					checkpoint_page[i + k] = CHECKPOINT_DONE;
					checkpoint_unlock(i + k);
				}
			else
				k = 0;
			interrupts_back(f);
			if (k) continue;
		}
		else
		{ /* up to the next 8 untouched ones */
			int calm = 0;
			for (; n < CHECKPOINT_BOUNCE && i + n < CHECKPOINT_PAGES && calm < 8; n++)
				calm = checkpoint_page[i + n] == CHECKPOINT_HELD ? calm + 1 : 0;
			if (calm == 8 && n > 8) n -= 8;
		}
		if (n > CHECKPOINT_BOUNCE) n = CHECKPOINT_BOUNCE;
		for (k = 0; k < n; k++)
		{
			int got = checkpoint_page[i + k] == CHECKPOINT_COPIED;
			if (got) checkpoint_fetch(checkpoint_bounce + (k << 12), CHECKPOINT_COPY(checkpoint_at[i + k])); /* it stays as it is */
			f = interrupts_off();
			if (checkpoint_page[i + k] == CHECKPOINT_HELD)
			{
				memcpy(checkpoint_bounce + (k << 12), CHECKPOINT_LIVE(i + k), 4096);
				checkpoint_unlock(i + k);
			}
			else if (checkpoint_page[i + k] == CHECKPOINT_COPIED)
			{
				if (!got)
				{
					interrupts_back(f);
					k--;
					continue;
				}
				checkpoint_free[checkpoint_free_n++] = checkpoint_at[i + k];
			}
			checkpoint_page[i + k] = CHECKPOINT_DONE;
			interrupts_back(f);
		}
		if (!checkpoint_torn && !checkpoint_put(i, checkpoint_bounce, n)) checkpoint_failed = 1;
	}
	f = interrupts_off();
	for (i = 0; i < CHECKPOINT_PAGES; i++)
	{
		if (checkpoint_page[i] == CHECKPOINT_HELD) checkpoint_unlock(i);
		checkpoint_page[i] = CHECKPOINT_DONE;
	}
	interrupts_back(f);
}
/* ---- */
#ifndef STALL_UNIT
int port_texture_loan(u8 **, int, u32);
int port_loan_softly(u8 **, int, u32);
static int checkpoint_borrow(void)
{
	int i;
	if (port_opt[O_checkpoint_room]) return port_loan_softly(checkpoint_loan, CHECKPOINT_LOANS, CHECKPOINT_LOAN << 12);
	if (!port_texture_loan(checkpoint_loan, CHECKPOINT_LOANS, CHECKPOINT_LOAN << 12)) return 0;
	for (i = CHECKPOINT_LOANS - 1; i >= 0; i--)
	{
		checkpoint_loan[2 * i + 1] = checkpoint_loan[i] + (CHECKPOINT_LOAN / 2 << 12);
		checkpoint_loan[2 * i] = checkpoint_loan[i];
	}
	return 1;
}
void port_texture_loan_end(void);
static int checkpoint_loaned;
volatile int port_stall_busy;
int port_stall_lost /* the checkpoint on the disk is no good */, port_stall_keep, port_stall_direct;
u32 port_stall_saves[8]; /* saves behind the game, refused, made again, written wrong, fewest places left, cr0, ms of the last, waits */
static void *checkpoint_event;
static u32 checkpoint_old_gate;
static u32 checkpoint_started;
static __attribute__((naked, used)) void checkpoint_gate(void)
{
	__asm__ volatile(
		"pushal\n movl 32(%%esp), %%eax\n movl %%cr2, %%edx\n cld\n pushl %%eax\n pushl %%edx\n call %P0\n addl $8, %%esp\n testl %%eax, %%eax\n popal\n jz 1f\n addl $4, %%esp\n iretl\n 1: jmpl *%c1\n"
		:
		: "i"(checkpoint_fault), "i"(&checkpoint_old_gate));
}
static u32 checkpoint_set_gate(u32 to) /* interrupts are off */
{
	struct __attribute__((packed)) {
		unsigned short limit;
		u32 base;
	} t;
	volatile unsigned short *e;
	u32 old;
	__asm__ volatile("sidt %0" : "=m"(t));
	e = (volatile unsigned short *)(t.base + 14 * 8);
	old = e[0] | (u32)e[3] << 16;
	e[0] = (unsigned short)to;
	e[3] = (unsigned short)(to >> 16);
	return old;
}
/* lines for the log, kept until the thread has time: a line and its flush cost the game 10 to 50 ms */
static volatile int checkpoint_all; /* now, all of them */
static char checkpoint_text[4096];
static volatile u32 checkpoint_text_in, checkpoint_text_out;
void port_log_write(char const *, int);
void port_freeze_look(void); /* system/freeze_report.h */
static void checkpoint_lines(void)
{
	char b[512];
	int n;
	u32 f;
	/* quiet_disk 2: each line written through and flushed holds up every read behind it. So lines are collected for 3 s and then wait (2 s
	   at most) until the game reads nothing. A checkpoint does not wait for them, and a crash writes them first (port_stall_rest) */
	if (port_opt[O_quiet_disk] & 2)
		for (n = 0; n < 500 && !port_stall_busy && !port_stall_direct && !checkpoint_all &&
			checkpoint_text_in - checkpoint_text_out < 3072 && (n < 300 || port_disk_reads() > 0);
			n++)
			Sleep(10);
	if (port_opt[O_quiet_disk] & 2 && port_stall_busy)
	{
		SetEvent(checkpoint_event);
		return;
	}
	for (;;)
	{
		f = interrupts_off();
		for (n = 0; n < (int)sizeof b && checkpoint_text_out != checkpoint_text_in;) b[n++] = checkpoint_text[checkpoint_text_out++ & 4095];
		interrupts_back(f);
		if (!n) return;
		port_log_write(b, n);
	}
}
static u32 EXP checkpoint_thread(void *unused)
{
	for (;;)
	{
		WaitForSingleObject(checkpoint_event, 1000);
		port_freeze_look();
		if (port_stall_busy)
		{
			u32 f;
			checkpoint_polite = 150;
			checkpoint_write_all();
			f = interrupts_off();
			checkpoint_set_gate(checkpoint_old_gate);
			interrupts_back(f);
			port_stall_saves[4] = checkpoint_least;
			port_stall_saves[6] = (tsc() - checkpoint_started) / MHZ / 1000;
			port_stall_note(STALL_BEHIND, checkpoint_started, CHECKPOINT_SIZE);
			port_stall_busy = 0;
		}
		checkpoint_lines();
	}
}
static int checkpoint_worker(void)
{
	void *h;
	if (checkpoint_event) return 1;
	if (!(checkpoint_event = CreateEventA(0, 0, 0, 0))) return 0;
	if (!(h = CreateThread(0, 16384, checkpoint_thread, 0, 0, 0)))
	{
		checkpoint_event = 0;
		return 0;
	}
	SetThreadPriority(h, 2);
	return 1; /* it nearly always waits for the disk; when a piece is there the next must follow at once */
}
int port_stall_line(char const *s, int n) /* 0: write it yourself */
{
	u32 f;
	int i, ok;
	if (port_stall_direct || !checkpoint_worker()) return 0;
	f = interrupts_off();
	ok = n <= 4096 - (int)(checkpoint_text_in - checkpoint_text_out);
	if (ok)
		for (i = 0; i < n; i++) checkpoint_text[checkpoint_text_in++ & 4095] = s[i];
	interrupts_back(f);
	if (ok) SetEvent(checkpoint_event);
	return ok;
}
/* the state as it is now goes to the start of this file. 0: not possible here, do it the old way */
int port_stall_save(void *file, void *state, unsigned size)
{
	u32 cr0, f;
	int i;
	if (port_stall_busy || (u32)state != CHECKPOINT_BASE || size != CHECKPOINT_SIZE) goto no;
	__asm__ volatile("movl %%cr0, %0" : "=r"(cr0));
	port_stall_saves[5] = cr0;
	if (!(cr0 & 0x10000)) goto no; /* the kernel lets itself write to read-only pages: nothing would be noticed */
	if (port_large_on && port_large_dir[CHECKPOINT_BASE >> 22] & 0x80) goto no;
	for (i = 0; i < CHECKPOINT_PAGES; i++)
		if ((CHECKPOINT_PTE(i) & 3) != 3) goto no;
	if (!checkpoint_worker() ||
		!(checkpoint_bounce || (checkpoint_bounce = MmAllocateContiguousMemoryEx(CHECKPOINT_BOUNCE << 12, 0, 0xffffffff, 4096, 4))))
		goto no;
	if (!checkpoint_borrow()) goto no;
	checkpoint_loaned = 1;
	checkpoint_file = file;
	checkpoint_started = tsc();
	f = interrupts_off();
	__asm__ volatile("sfence");
	checkpoint_old_gate = checkpoint_set_gate((u32)checkpoint_gate);
	checkpoint_begin();
	port_stall_busy = 1;
	interrupts_back(f);
	SetEvent(checkpoint_event);
	port_stall_saves[0]++;
	return 1;
no:
	port_stall_saves[1]++;
	return 0;
}
/* until the save is on the disk: before the state is read back, replaced or cleared (the disk writes to memory without asking the page
   table), and before the page fault gate changes hands */
void port_stall_finish(void)
{
	u32 t = tsc();
	int i;
	if (port_stall_busy)
	{
		port_stall_saves[7]++;
		checkpoint_hurry = 1;
		for (i = 0; port_stall_busy && i < 30000; i++) Sleep(1);
		port_stall_note(STALL_WAIT, t, CHECKPOINT_SIZE);
	}
	checkpoint_hurry = 0;
	if (checkpoint_torn || checkpoint_failed)
	{
		port_stall_saves[checkpoint_torn ? 2 : 3]++;
		checkpoint_torn = checkpoint_failed = 0;
		t = tsc();
		if (!checkpoint_put(0, CHECKPOINT_LIVE(0), CHECKPOINT_PAGES))
		{
			port_stall_lost = 1;
			port_log("!checkpoint: could not write the saved game");
		}
		port_stall_note(STALL_SAVE, t, CHECKPOINT_SIZE);
	}
	if (checkpoint_loaned && !port_stall_busy && !port_stall_direct)
	{
		checkpoint_loaned = 0;
		port_texture_loan_end();
	}
}
/* the 64 KB the disk writes from: taken at the first checkpoint and kept. The update page needs them more; the next checkpoint takes them
   again, and without them it is written the old way */
__declspec(dllimport) void EXP MmFreeContiguousMemory(void *);
void port_stall_give(void)
{
	port_stall_finish();
	if (port_stall_busy || !checkpoint_bounce) return;
	MmFreeContiguousMemory(checkpoint_bounce);
	checkpoint_bounce = 0;
}
void port_stall_end_all(void)
{
	checkpoint_all = 1;
	port_stall_finish();
	if (checkpoint_text_in != checkpoint_text_out) checkpoint_lines();
	checkpoint_all = 0;
}
/* a crash: what was not written yet, before the report itself */
void port_stall_rest(void)
{
	char b[512];
	int n;
	u32 f;
	if (!(port_opt[O_quiet_disk] & 2)) return;
	for (;;)
	{
		f = interrupts_off();
		for (n = 0; n < (int)sizeof b && checkpoint_text_out != checkpoint_text_in;) b[n++] = checkpoint_text[checkpoint_text_out++ & 4095];
		interrupts_back(f);
		if (!n) return;
		port_log_write(b, n);
	}
}
#endif
