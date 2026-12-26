/* Which wait was it? The last 256 waits over 5 ms, with kind, length, size, what was waited for and what else the disk was doing; and long pictures. Option disk9_log. Read by agents/disk9.show.py.
   9 KB. Written only when something took long: in between, one clock reading where the port already read it for pace6_log. Included by prof.c after pace6_log.h; kinds: PACE6_ and DISK9_ in prof.h */
enum { DISK9_ROWS = 256, DISK9_KINDS = 24 };
struct port_disk9_row { u32 at /* ms */, us, bytes, what /* texture, sound: tag; section, read: place in the map file; picture: us of its longest phase */, step, picture; u8 kind, flags /* 1 a checkpoint is being written, 2 the log is, 4 other thread than the game's, 8 the game waited for this read */, reads /* at the disk */, phase; u32 refused /* checkpoints without room so far */; };
struct port_disk9_row port_disk9_rows[DISK9_ROWS]; volatile u32 port_disk9_at; struct { u32 count, us, longest; } port_disk9_sum[DISK9_KINDS];
volatile int port_disk9_logging;	/* the log is being written */
unsigned long __stdcall GetTickCount(void); long port_disk_reads(void); extern volatile int port_pace6_busy; extern u32 port_pace6_saves[8]; static int g_phase;
static void disk9_row(int kind, u32 us, u32 bytes, u32 what, int flags, int phase)
{
	struct port_disk9_row *r; u32 f;
	__asm__ volatile("pushfl; popl %0; cli" : "=r"(f) : : "memory");
	r = &port_disk9_rows[port_disk9_at++ & (DISK9_ROWS - 1)]; r->kind = 0;
	port_disk9_sum[kind].count++; port_disk9_sum[kind].us += us; if (us > port_disk9_sum[kind].longest) port_disk9_sum[kind].longest = us;
	r->us = us; r->bytes = bytes; r->what = what; r->flags = flags | (port_pace6_busy != 0) | (port_disk9_logging != 0) << 1; r->reads = port_disk_reads(); r->phase = phase; r->refused = port_pace6_saves[1];
	r->at = GetTickCount(); r->picture = port_pictures; r->step = game_time_initialized() ? game_time_get() : 0; r->kind = kind;
	__asm__ volatile("pushl %0; popfl" : : "r"(f) : "cc", "memory");
}
void port_disk9_note(int kind, unsigned start, unsigned bytes, unsigned what)
{
	u32 us = tsc() - start; int flags = 0;
	if (us < 5000u * MHZ || !port_opt[O_disk9_log]) return;
	us /= MHZ;
	switch (kind)
	{
	case PACE6_BEHIND: case PACE6_BETWEEN: case PACE6_PICTURE: return;	/* nobody waits; counted by disk9_picture */
	case PACE6_PRESENT: case PACE6_CHIP_LEAD: case PACE6_CHIP_IDLE: if (us < 40000) return; break;	/* waiting for the screen is ordinary */
	case PACE6_READ: flags = 12; if (us < 40000) return; break;	/* the thread that reads; the game's own wait has its row too */
	case DISK9_SLOW: flags = 4; if (us < 40000) return; break;
	case PACE6_LOGLINE: if (port_opt[O_pace6_quiet] && !port_pace6_direct) flags = 4; break;
	}
	disk9_row(kind, us, bytes, what, flags, g_phase);
}
/* a picture that took over 25 ms and half as long again as they do now (at 30 a second 33 ms are ordinary) */
static void disk9_picture(u32 us, u32 const *cpu)
{
	static u32 usual = 16700; int i, w = 0;
	if (us > 25000 && us > usual + usual / 2 && port_opt[O_disk9_log])
	{
		for (i = 1; i < NUMBER_OF_PORT_PHASES; i++) if (cpu[i] > cpu[w]) w = i;
		disk9_row(PACE6_PICTURE, us, 0, cpu[w] / MHZ, 0, w);
	}
	usual = (usual * 15 + (us > 100000 ? 100000 : us)) / 16;
}
