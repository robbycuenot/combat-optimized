/* the part of the updater that is always there: see update.h */
#include "port/update/update.h"
#include "port/update/files.h"
#include "port/system/port.h"
typedef unsigned char u8;
typedef unsigned long u32;
#define EXP __stdcall
void *EXP CreateThread(void *, u32, u32(EXP *)(void *), void *, u32, u32 *);
int EXP SetThreadPriority(void *, int);
int EXP CloseHandle(void *);
int port_sections(char const *start, int on);
int port_first_start_idle(u32 *from, u32 *to);
void port_first_start_idle_end(void);
void port_restart_as(char const *file);
int port_update_work(u32 from, u32 to); /* work.c */
int network_quiet(void);
void port_stall_give(void);
void port_mem(char const *when);
__declspec(dllimport) long EXP NtAllocateVirtualMemory(void **, u32, u32 *, u32, u32);
__declspec(dllimport) long EXP NtFreeVirtualMemory(void **, u32 *, u32);
void port_log(char const *, ...);
int memcmp(void const *, void const *, unsigned);

int volatile port_update_job;
char const *port_report_problem;
char port_report_id[33], port_report_code[16], port_report_message[161];
int volatile port_update_state, port_update_why, port_update_done, port_update_go, port_update_stop, port_update_count;
struct update_version port_update_list[UPDATE_VERSIONS + 1];
char port_update_version[20];
struct update_notes *volatile port_update_notes;
int volatile port_update_notes_count, port_update_notes_wait;
void (*volatile port_update_receive)(u8 const *frame, int size); /* network.c, while it is loaded */
static u32 g_from, g_to;
static int volatile g_ended; /* 1: at an end, 2: but the network chip still needs its memory */
static int g_kept; /* so the sections of the last time are still there */

/* ordinary memory is short: the thread is made with a small stack and works on a large one, at the start of the memory the menu leaves
   unused */
enum { WORK_STACK = 65536 };
static u32 EXP work(void *unused)
{
	u32 kept, top = g_from + WORK_STACK, from = top, to = g_to;
	int r;
	__asm__ volatile("movl %%esp, %1\n movl %2, %%esp\n pushl %4\n pushl %3\n call *%5\n movl %1, %%esp"
		: "=a"(r), "=&b"(kept)
		: "r"(top - 8), "S"(from), "D"(to), "c"(port_update_work)
		: "edx", "cc", "memory");
	g_ended = r ? 1 : 2;
	return 0;
}
void port_update_open(int job)
{
	void *h = 0;
	if (port_update_state) return;
	port_update_job = job;
	port_log(job == JOB_REPORT ? "report: started" : "update: page opened");
	port_update_state = UPDATE_LOOKING;
	port_update_done = port_update_count = port_update_go = port_update_stop = g_ended = 0;
	port_update_notes = 0;
	port_update_notes_wait = 0;
	port_stall_give();
	port_mem("update page");
	if (g_kept && network_quiet()) g_kept = !port_sections("Hupd", 0); /* they must come fresh: all in them is as they were left */
	if (g_kept)
		port_update_why = WHY_NETWORK;
	else if (!port_first_start_idle(&g_from, &g_to))
		port_update_why = WHY_MEMORY;
	else if (!port_sections("Hupd", 1) || !(h = CreateThread(0, 16384, work, 0, 0, 0)))
		port_update_why = WHY_MEMORY;
	port_mem("update page, loaded");
	if (!h)
	{
		if (!g_kept) port_sections("Hupd", 0); /* what was loaded before one failed */
		port_update_state = UPDATE_FAILED;
		g_ended = 1;
		return;
	}
	SetThreadPriority(h, -1);
	CloseHandle(h);
}
int port_update_over(void)
{
	port_update_stop = 1;
	if (!port_update_state) return 1;
	if (!g_ended) return 0;
	if (g_ended == 2) g_kept = 1;
	else if (!g_kept) port_sections("Hupd", 0);
	port_update_notes = 0; /* they lie in the borrowed memory */
	port_first_start_idle_end();
	port_log("%s: closed, %d", port_update_job == JOB_REPORT ? "report" : "update", g_ended);
	port_update_state = UPDATE_NOTHING;
	return 1;
}
#define MARK "-update"
void port_update_restart(void)
{
	file_name f;
	int i, at = 0;
	file_next(&f);
	for (i = 0; f.s[i]; i++)
		if (f.s[i] == '\\') at = i + 1;
	port_restart_as(f.s + at);
}

/* ---- the new version runs as NAME-update.xbe. It keeps the old NAME.xbe as NAME-previous.xbe and puts itself in its place: a program
   cannot replace itself while it runs, and this way the old one goes only when the new one has started. Each copy is written under another
   name, read again and compared; until the last step the old one is whole */
static u8 (*update_copy)[32768]; /* two; only there while they are used */
#define g_a update_copy[0]
#define g_b update_copy[1]
static int same(file_name const *one, file_name const *other)
{
	void *f = file_open(one, 0), *t = file_open(other, 0);
	int n, ok = f && t;
	u32 at;
	for (at = 0; ok; at += n)
	{
		n = file_read(f, at, g_a, sizeof g_a);
		ok = file_read(t, at, g_b, sizeof g_b) == n && !memcmp(g_a, g_b, n);
		if (n <= 0) break;
	}
	if (t) NtClose(t);
	if (f) NtClose(f);
	return ok && at > 0;
}
static int copy(file_name const *from, file_name const *to)
{
	void *f = file_open(from, 0), *t = f ? file_open(to, 1) : 0;
	int n, ok = t != 0;
	u32 at = 0;
	while (ok && (n = file_read(f, at, g_a, sizeof g_a)) > 0)
	{
		ok = file_write(t, at, g_a, n);
		at += n;
	}
	ok = ok && at > 0 && file_flush(t);
	if (t) NtClose(t);
	if (f) NtClose(f);
	return ok && same(from, to);
}
void port_update_first(void)
{
	static file_name me, place, before, half;
	static int done; /* the mode is chosen more than once at a start */
	int i, mark = file_mark(), step = 0;
	if (done++) return;
	if (!file_beside(&place, 0, ".xbe") || !file_beside(&half, 0, "-half.xbe")) return;
	if (mark)
	{
		if (!file_beside(&me, 0, mark == 1 ? "-update.xbe" : "-update2.xbe") || !file_beside(&before, 0, "-previous.xbe")) return;
		void *at = 0;
		u32 size = 2 * sizeof *update_copy;
		if (NtAllocateVirtualMemory(&at, 0, &size, 0x3000 /* MEM_RESERVE | MEM_COMMIT */, 4 /* PAGE_READWRITE */) < 0)
		{
			port_log("!update: no memory to take its place");
			return;
		}
		update_copy = at;
		if (same(&me, &place)) step = 2; /* started under this name once more: it is in its place, and the old one is kept already */
		else if (copy(&place, &half) && file_rename(&half, &before)) step = 1;
		if (step == 1 && copy(&me, &half) && file_rename(&half, &place)) step = 2;
		if (step != 2) file_delete(&half);
		size = 0;
		NtFreeVirtualMemory(&at, &size, 0x8000 /* MEM_RELEASE */);
		port_log("update: %s", step == 2 ? "in its place" : step ? "could not take its place" : "the old version could not be kept");
		return;
	}
	/* started from its place: the files it came as are no longer needed */
	file_delete(&half);
	for (i = 1; i < 3; i++)
		if (file_beside(&half, 0, i == 1 ? "-update.xbe" : "-update2.xbe")) file_delete(&half);
}
