/* The last 32 stalls longer than 3 ms (option pace6_log): what, how much, how long, when. Read by agents/pace6.show.py. Included by prof.c, kinds in prof.h. */
struct { u32 kind, bytes, us, step, picture, ends; } port_pace6[32]; volatile u32 port_pace6_at; extern int port_pictures; long game_time_get(void); unsigned char game_time_initialized(void);
void port_pace6_note(int kind, unsigned start, unsigned bytes) { port_wait_note(kind, start, bytes, 0); }
void port_wait_note(int kind, unsigned start, unsigned bytes, unsigned what)
{
	u32 now, us, i, f; port_disk9_note(kind, start, bytes, what); if (!port_opt[O_pace6_log]) return;
	now = tsc(); us = (now - start) / MHZ; if (us < 3000 || us > 5000000) return;
	__asm__ volatile("pushfl; popl %0; cli" : "=r"(f) : : "memory"); i = port_pace6_at++ & 31; __asm__ volatile("pushl %0; popfl" : : "r"(f) : "cc", "memory");
	port_pace6[i].kind = kind; port_pace6[i].bytes = bytes; port_pace6[i].us = us; port_pace6[i].step = game_time_initialized() ? game_time_get() : 0; port_pace6[i].picture = port_pictures; port_pace6[i].ends = now;
}
