/* Which wait was it? The last 256 waits over 5 ms, with kind, length, size, what was waited for and what else the disk was doing; and long
   pictures. Option wait_log. Read by a tool of ours that is not in the repository. 9 KB. Written only when something took long: in between,
   one clock reading where the port already read it for stall_log. Included by frame.c after stall_log.h; kinds: STALL_ and WAIT_LOG_ in
   port.h */
enum { WAIT_LOG_ROWS = 256, WAIT_LOG_KINDS = 24 };
struct port_wait_log_row {
	u32 at /* ms */, us, bytes, what /* texture, sound: tag; section, read: place in the map file; picture: us of its longest phase */,
		step, picture;
	u8 kind, flags /* 1 a checkpoint is being written, 2 the log is, 4 other thread than the game's, 8 the game waited for this read */,
		reads /* at the disk */, phase;
	u32 refused /* checkpoints without room so far */;
};
struct port_wait_log_row port_wait_log_rows[WAIT_LOG_ROWS];
volatile u32 port_wait_log_at;
struct {
	u32 count, us, longest;
} port_wait_log_sum[WAIT_LOG_KINDS];
volatile int port_wait_log_logging; /* the log is being written */
unsigned long __stdcall GetTickCount(void);
long port_disk_reads(void);
extern volatile int port_stall_busy;
extern u32 port_stall_saves[8];
static int g_phase;
static void wait_log_row(int kind, u32 us, u32 bytes, u32 what, int flags, int phase)
{
	struct port_wait_log_row *r;
	u32 f;
	__asm__ volatile("pushfl; popl %0; cli" : "=r"(f) : : "memory");
	r = &port_wait_log_rows[port_wait_log_at++ & (WAIT_LOG_ROWS - 1)];
	r->kind = 0;
	port_wait_log_sum[kind].count++;
	port_wait_log_sum[kind].us += us;
	if (us > port_wait_log_sum[kind].longest) port_wait_log_sum[kind].longest = us;
	r->us = us;
	r->bytes = bytes;
	r->what = what;
	r->flags = flags | (port_stall_busy != 0) | (port_wait_log_logging != 0) << 1;
	r->reads = port_disk_reads();
	r->phase = phase;
	r->refused = port_stall_saves[1];
	r->at = GetTickCount();
	r->picture = port_pictures;
	r->step = game_time_initialized() ? game_time_get() : 0;
	r->kind = kind;
	__asm__ volatile("pushl %0; popfl" : : "r"(f) : "cc", "memory");
}
void port_wait_log_note(int kind, unsigned start, unsigned bytes, unsigned what)
{
	u32 us = tsc() - start;
	int flags = 0;
	if (us < 5000u * MHZ || !port_opt[O_wait_log]) return;
	us /= MHZ;
	switch (kind)
	{
	case STALL_BEHIND:
	case STALL_BETWEEN:
	case STALL_PICTURE: return; /* nobody waits; counted by wait_log_picture */
	case STALL_PRESENT:
	case STALL_CHIP_LEAD:
	case STALL_CHIP_IDLE:
		if (us < 40000) return;
		break; /* waiting for the screen is ordinary */
	case STALL_READ:
		flags = 12;
		if (us < 40000) return;
		break; /* the thread that reads; the game's own wait has its row too */
	case WAIT_LOG_SLOW:
		flags = 4;
		if (us < 40000) return;
		break;
	case STALL_LOGLINE:
		if (port_opt[O_background_log] && !port_stall_direct) flags = 4;
		break;
	}
	wait_log_row(kind, us, bytes, what, flags, g_phase);
}
/* a picture that took over 25 ms and half as long again as they do now (at 30 a second 33 ms are ordinary) */
static void wait_log_picture(u32 us, u32 const *cpu)
{
	static u32 usual = 16700;
	int i, w = 0;
	if (us > 25000 && us > usual + usual / 2 && port_opt[O_wait_log])
	{
		for (i = 1; i < NUMBER_OF_PORT_PHASES; i++)
			if (cpu[i] > cpu[w]) w = i;
		wait_log_row(STALL_PICTURE, us, 0, cpu[w] / MHZ, 0, w);
	}
	usual = (usual * 15 + (us > 100000 ? 100000 : us)) / 16;
}
