/* The last 32 stalls longer than 3 ms (option stall_log): what, how much, how long, when. Included by frame.c, kinds in prof.h. */
struct {
	u32 kind, bytes, us, step, picture, ends;
} port_stall[32];
volatile u32 port_stall_at;
extern int port_pictures;
long game_time_get(void);
unsigned char game_time_initialized(void);
void port_stall_note(int kind, unsigned start, unsigned bytes) { port_wait_note(kind, start, bytes, 0); }
void port_wait_note(int kind, unsigned start, unsigned bytes, unsigned what)
{
	u32 now, us, i, f;
	port_wait_log_note(kind, start, bytes, what);
	if (!port_opt[O_stall_log]) return;
	now = tsc();
	us = (now - start) / MHZ;
	if (us < 3000 || us > 5000000) return;
	__asm__ volatile("pushfl; popl %0; cli" : "=r"(f) : : "memory");
	i = port_stall_at++ & 31;
	__asm__ volatile("pushl %0; popfl" : : "r"(f) : "cc", "memory");
	port_stall[i].kind = kind;
	port_stall[i].bytes = bytes;
	port_stall[i].us = us;
	port_stall[i].step = game_time_initialized() ? game_time_get() : 0;
	port_stall[i].picture = port_pictures;
	port_stall[i].ends = now;
}
