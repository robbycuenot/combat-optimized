/* Watches how the game uses animations and models and how long the disk takes, to judge loading just in time (agents/probe8.md). It changes nothing: it notes and sends.
   Option probe8: 0 off (nothing is allocated, one test per use of an animation); bit 1 notes; bit 2 also makes test reads through cache_file_read, one at a time,
   into the hole between the tags and the level section, where nothing lies; the value from bit 8 on: pictures between two test reads (0: 3).
   All memory (P8 below, under 64 KB) is asked for at the first use. Included by prof.c. Read by agents/probe8.py: the two must agree. */
enum { P8_RING = 2048, P8_TABLE = 2048, P8_REQUESTS = 512, P8_SEND = 84, P8_PIECES = 16, P8_GAP = 11185 /* half a second in units of 32768 cycles (44.7 us): used again after a longer pause is a new event */ };
enum { P8_ANIMATION = 1, P8_MODEL, P8_CREATED, P8_READ, P8_TEST, P8_CLOCK, P8_MARK };
enum { P8_OPENED = 1, P8_CLOSED, P8_SAVE_BEGINS, P8_SAVE_ENDS, P8_SECTION, P8_STEP_BACK };
struct p8_event { u32 at, what /* kind | (step or place in the file / 512) << 8 */, a, b; };
struct p8_head { u32 first, count, in, run, ring, table, at, step, lost, option, cycles, uses, pictures, free_kb, hole_kb, table_full; char map[16]; };   /* 80 bytes */
struct p8 { struct p8_event ring[P8_RING]; struct { u32 key, last; } table[P8_TABLE]; u32 issued[P8_REQUESTS]; u8 from[P8_REQUESTS]; struct { struct p8_head h; struct p8_event e[P8_SEND]; } out; };
typedef char p8_size_check[sizeof(struct p8) <= 65536 ? 1 : -1];
static struct p8 *p8; static u32 p8_in, p8_out, p8_run, p8_now, p8_cycles, p8_uses, p8_pictures, p8_full; static int p8_was, p8_failed;
/* the one test read under way */
static volatile unsigned char p8_flag[P8_PIECES]; static volatile int p8_left; static u32 p8_began, p8_bytes, p8_place, p8_quiet; static int p8_pattern, p8_others, p8_saving;
#ifdef P8_PC		/* the frozen game on the PC (agents/probe8.play.sh): memory in the level's hole, the clock from the game's steps, nothing sent */
#define P8_CLOCK_NOW ((u32)game_time_get() * 746 + 1)
#define P8_CLI(f) (f = 0)
#define P8_STI(f) (void)(f)
#define port_tool_memory(n) ((void *)0x812b0000)
#define port_net_send(k, d, n) (void)0
#endif
#ifndef P8_CLOCK_NOW
#define P8_CLOCK_NOW p8_clock()
static u32 p8_clock(void) { u32 a, d; __asm__ volatile("rdtsc" : "=a"(a), "=d"(d)); return (d << 17 | a >> 15) | 1; }
#define P8_CLI(f) __asm__ volatile("pushfl; popl %0; cli" : "=r"(f) : : "memory")
#define P8_STI(f) __asm__ volatile("pushl %0; popfl" : : "r"(f) : "cc", "memory")
#endif
static u32 p8_step(void) { return game_time_initialized() ? (u32)game_time_get() & 0xffffff : 0; }
/* from the game's thread and from the reading thread */
static void p8_note(int kind, u32 high, u32 a, u32 b)
{
	struct p8_event *e; u32 f, at = P8_CLOCK_NOW; if (!p8) return;
	P8_CLI(f); e = &p8->ring[p8_in & (P8_RING - 1)]; e->at = at; e->what = (u32)kind | high << 8; e->a = a; e->b = b; p8_in++; P8_STI(f);
}
static u32 p8_20us(u32 cycles) { cycles /= 20 * MHZ; return cycles > 65535 ? 65535 : cycles; }
/* kind: animation (key: its address) or model (address + level of detail). An event only for the first use and after a pause */
__attribute__((noinline, cold)) static void p8_use(int kind, u32 key)
{
	u32 h = key * 2654435761u >> 21, i, last, t = 0;
#ifdef P8_PC
	if (!p8) { p8 = port_tool_memory(sizeof *p8); memset(p8, 0, sizeof *p8); } p8_now = P8_CLOCK_NOW; p8->out.h.uses = p8_uses + 1; p8->out.h.in = p8_in; p8->out.h.at = p8_now;
#endif
	if (!p8 || !p8_now) return;
	if (!(++p8_uses & 15)) t = tsc();
	for (i = 0; i < 32; i++, h = (h + 1) & (P8_TABLE - 1))
	{
		if (p8->table[h].key == key) { last = p8->table[h].last; p8->table[h].last = p8_now; if (p8_now - last > P8_GAP) p8_note(kind, p8_step(), key, last); break; }
		if (!p8->table[h].key) { p8->table[h].key = key; p8->table[h].last = p8_now; p8_note(kind, p8_step(), key, 0); break; }
	}
	if (i == 32) p8_full++;
	if (t) p8_cycles += tsc() - t;                                               /* of every 16th */
}
__attribute__((noinline, cold)) static void p8_created(int type, u32 definition, u32 graph)
{
	if (type > 2 && (graph & 0xffff) == 0xffff) return;                         /* 0 biped, 1 vehicle, 2 weapon; others only with animations */
	p8_note(P8_CREATED, p8_step(), (definition & 0xffff) | (u32)type << 16, graph & 0xffff);
}
struct p8_tag { u32 group, parents[2]; long index; char *name; void *base; u32 unused[2]; }; extern struct p8_tag *global_tag_instances;		/* cache_files.h */
/* the reads of the game: asked for, given to the disk, done */
__attribute__((noinline, cold)) static void p8_asked(int request, long tag)
{
	u32 group = tag != -1 && global_tag_instances ? global_tag_instances[tag & 0xffff].group : 0;
	if (p8) { p8->issued[request] = 0; p8->from[request] = group == 0x6269746d /* bitm */ ? 1 : group == 0x736e6421 /* snd! */ ? 2 : 0; }
}
__attribute__((noinline, cold)) static void p8_issued(int request) { if (p8) p8->issued[request] = tsc() | 1; }
/* in the reading thread, before the reader is told */
__attribute__((noinline, cold)) static void p8_done(int request, u32 asked, u32 place, u32 bytes, void volatile *flag, int others)
{
	u32 now = tsc(), issued; if (!p8 || !(issued = p8->issued[request])) return;
	p8->issued[request] = 0;
	if ((u8 volatile *)flag >= p8_flag && (u8 volatile *)flag < p8_flag + P8_PIECES)
	{
		if (--p8_left) return;
		p8_note(P8_TEST, p8_place >> 9, p8_bytes >> 9 | p8_20us(issued - asked) << 16, p8_20us(now - p8_began) | (u32)(p8_pattern | (p8_saving | port_pace6_busy) << 2) << 16 | (u32)p8_others << 24);
		return;
	}
	p8_note(P8_READ, place >> 9, (bytes >> 9 > 65535 ? 65535 : bytes >> 9) | p8_20us(issued - asked) << 16, p8_20us(now - issued) | (u32)p8->from[request] << 16 | (u32)(others > 255 ? 255 : others) << 24);
}
short cache_file_read(long, long, long, void *, unsigned char *, unsigned char); int port_probe8_map(char *name, u32 *size, u32 *tags, u32 *tags_size); u32 port_probe8_hole(u32 *start);
/* the level's section is about to be loaded, perhaps over the hole: no test read may still be writing there */
__attribute__((noinline, cold)) static void p8_section(u32 place) { int i; p8_note(P8_MARK, p8_step(), P8_SECTION, place); for (i = 0; p8_left > 0 && i < 5000; i++) Sleep(1); p8_quiet = 0; }
static void p8_test(int every)
{
	static u8 const sizes[] = { 0, 2, 4, 0, 2, 6, 0, 2, 4, 0, 2, 8, 0, 4, 2 };    /* 4 KB << this */
	static u32 turn, seed = 12345, end; u32 file, tags, tags_size, hole, start, piece, size, from, room; char name[16]; int n, i;
	if (p8_left > 0) { p8_quiet = 0; return; }
	if (++p8_quiet < (u32)every || !game_time_initialized() || !port_probe8_map(name, &file, &tags, &tags_size)) return;
	hole = port_probe8_hole(&start); size = 4096u << sizes[(turn >> 2) % sizeof sizes];
	piece = hole > 0x100000 ? 0x100000 : hole & ~4095u; if (piece > size) piece = size;
	if (!piece || (size + piece - 1) / piece > P8_PIECES) { turn = (turn | 3) + 1; return; }      /* no room for this size here */
	seed = seed * 1664525 + 1013904223; p8_pattern = turn & 1 ? 1 : turn & 2 ? 2 : 0;           /* somewhere in the file, right behind that, somewhere in the tags, right behind that */
	from = p8_pattern == 2 ? tags : 4096; room = p8_pattern == 2 ? tags_size : file - 4096;
	if (room < size + 8192 || file < size + 8192) { turn = (turn | 3) + 1; return; }
	p8_place = p8_pattern == 1 ? end : (from + (seed >> 8) % ((room - size) >> 12) * 4096) & ~4095u;
	if (p8_place + size > file) p8_place = 4096;
	turn++; end = p8_place + size; p8_bytes = size; n = (size + piece - 1) / piece; p8_others = port_disk_reads() > 255 ? 255 : port_disk_reads(); p8_saving = port_pace6_busy;
	p8_left = n; p8_began = tsc(); p8_quiet = 0;
	for (i = 0; i < n; i++) cache_file_read(-1, p8_place + i * piece, piece, (void *)start, (unsigned char *)&p8_flag[i], 0);      /* more than one piece: over each other, only the time counts */
}
/* after every picture, while the option is on and once after */
__attribute__((noinline, cold)) static void p8_picture(void)
{
	static u32 clock, saves, step, idle; static char map[16]; char name[16]; u32 a, b, c, n, i, now; int on = P8_ON;
	if (!p8)
	{
		if (p8_failed) return;
		if (!(p8 = port_tool_memory(sizeof *p8))) { p8_failed = 1; port_log("probe8: no memory"); return; }
	}
	now = P8_CLOCK_NOW;
	if (on && !p8_was) { memset(p8->table, 0, sizeof p8->table); memset(p8->issued, 0, sizeof p8->issued); memset(map, 0, sizeof map); p8_in = p8_out = p8_cycles = p8_uses = p8_pictures = p8_full = 0; p8_run++; saves = 0; clock = 0; step = 0; }
	p8_was = on; p8_pictures++;
	if (on)
	{
		memset(name, 0, sizeof name); if (!port_probe8_map(name, &a, &b, &c)) name[0] = 0;
		if (memcmp(name, map, sizeof map)) { memset(p8->table, 0, sizeof p8->table); memcpy(map, name, sizeof map); p8_note(P8_MARK, p8_step(), name[0] ? P8_OPENED : P8_CLOSED, 0); }
		p8_now = now; n = p8_step();
		if (n + 1 < step) p8_note(P8_MARK, n, P8_STEP_BACK, step);
		step = n;
		if ((port_pace6_busy != 0) != saves) { saves = port_pace6_busy != 0; p8_note(P8_MARK, n, saves ? P8_SAVE_BEGINS : P8_SAVE_ENDS, port_pace6_saves[6]); }
		if (now - clock > P8_GAP) { clock = now; p8_note(P8_CLOCK, n, g_free_kb, port_probe8_hole(&a) >> 10); }
		if (on & 2) p8_test(on >> 8 ? on >> 8 : 3);
	}
	else p8_now = 0;
	if (p8_in == p8_out && on && ++idle < 16) return;
	idle = 0; n = p8_in - p8_out; if (n > P8_RING) { p8_out = p8_in - P8_RING; n = P8_RING; }
	if (n > P8_SEND) n = P8_SEND;
	for (i = 0; i < n; i++) p8->out.e[i] = p8->ring[(p8_out + i) & (P8_RING - 1)];
	{
		struct p8_head *h = &p8->out.h; h->first = p8_out; h->count = n; h->in = p8_in; h->run = p8_run; h->ring = (u32)(unsigned long)p8->ring; h->table = (u32)(unsigned long)p8->table; h->at = now; h->step = p8_step();
		h->lost = p8_in > P8_RING ? p8_in - P8_RING : 0; h->option = on; h->cycles = p8_cycles; h->uses = p8_uses; h->pictures = p8_pictures; h->free_kb = g_free_kb; h->hole_kb = 0; h->table_full = p8_full; memcpy(h->map, map, 16);
	}
	p8_out += n; port_net_send(10, &p8->out, sizeof p8->out.h + n * sizeof(struct p8_event));                /* lost on the way: probe8.py reads it out of the ring */
}
/* what the game calls. The test of the switch is here and not there: a branch more changes the shape of a function, and the compiler then throws its profile away
   (render_model became three times smaller and slower). The linker puts these in line afterwards */
void port_probe8_use(int kind, u32 key) { if (P8_ON) p8_use(kind, key); }
void port_probe8_created(int type, u32 definition, u32 graph) { if (P8_ON) p8_created(type, definition, graph); }
void port_probe8_asked(int request, long tag) { if (P8_ON) p8_asked(request, tag); }
void port_probe8_issued(int request) { if (P8_ON) p8_issued(request); }
void port_probe8_done(int request, u32 asked, u32 place, u32 bytes, void volatile *flag, int others) { if (P8_ON || p8_left) p8_done(request, asked, place, bytes, flag, others); }
void port_probe8_section(u32 place) { if (P8_ON || p8_left) p8_section(place); }
__attribute__((noinline)) static void port_probe8_picture(void) { if (P8_ON || p8_was) p8_picture(); }
#ifdef P8_PC
#undef port_tool_memory
#undef port_net_send
__attribute__((used)) short p8_read_at_once(long a, long b, long c, void *d, unsigned char *done, unsigned char e) { *done = 1; return 0; }
#endif
