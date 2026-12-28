/* Watches how the game uses animations and models and how long the disk takes, to judge loading just in time. It changes nothing: it notes
   and sends. Option test_probe: 0 off (nothing is allocated, one test per use of an animation); bit 1 notes; bit 2 also makes test reads
   through cache_file_read, one at a time, into the hole between the tags and the level section, where nothing lies; the value from bit 8
   on: pictures between two test reads (0: 3). All memory (COLD below, under 64 KB) is asked for at the first use. Included by prof.c. Read
   by a tool of ours that is not in the repository: the two must agree. */
enum {
	COLD_RING = 2048,
	COLD_TABLE = 2048,
	COLD_REQUESTS = 512,
	COLD_SEND = 84,
	COLD_PIECES = 16,
	COLD_GAP = 11185 /* half a second in units of 32768 cycles (44.7 us): used again after a longer pause is a new event */
};
enum { COLD_ANIMATION = 1, COLD_MODEL, COLD_CREATED, COLD_READ, COLD_TEST, COLD_CLOCK, COLD_MARK };
enum { COLD_OPENED = 1, COLD_CLOSED, COLD_SAVE_BEGINS, COLD_SAVE_ENDS, COLD_SECTION, COLD_STEP_BACK };
struct cold_event {
	u32 at, what /* kind | (step or place in the file / 512) << 8 */, a, b;
};
struct cold_head {
	u32 first, count, in, run, ring, table, at, step, lost, option, cycles, uses, pictures, free_kb, hole_kb, table_full;
	char map[16];
}; /* 80 bytes */
struct p8 {
	struct cold_event ring[COLD_RING];
	struct {
		u32 key, last;
	} table[COLD_TABLE];
	u32 issued[COLD_REQUESTS];
	u8 from[COLD_REQUESTS];
	struct {
		struct cold_head h;
		struct cold_event e[COLD_SEND];
	} out;
};
typedef char cold_size_check[sizeof(struct p8) <= 65536 ? 1 : -1];
static struct p8 *p8;
static u32 cold_in, cold_out, cold_run, cold_now, cold_cycles, cold_uses, cold_pictures, cold_full;
static int cold_was, cold_failed;
/* the one test read under way */
static volatile unsigned char cold_flag[COLD_PIECES];
static volatile int cold_left;
static u32 cold_began, cold_bytes, cold_place, cold_quiet;
static int cold_pattern, cold_others, cold_saving;
/* the frozen game on the PC (an offline check that is not in the repository): memory in the level's hole, the clock from the game's steps,
   nothing sent */
#ifdef COLD_PC
#define COLD_CLOCK_NOW ((u32)game_time_get() * 746 + 1)
#define COLD_CLI(f) (f = 0)
#define COLD_STI(f) (void)(f)
#define port_tool_memory(n) ((void *)0x812b0000)
#define port_net_send(k, d, n) (void)0
#endif
#ifndef COLD_CLOCK_NOW
#define COLD_CLOCK_NOW cold_clock()
static u32 cold_clock(void)
{
	u32 a, d;
	__asm__ volatile("rdtsc" : "=a"(a), "=d"(d));
	return (d << 17 | a >> 15) | 1;
}
#define COLD_CLI(f) __asm__ volatile("pushfl; popl %0; cli" : "=r"(f) : : "memory")
#define COLD_STI(f) __asm__ volatile("pushl %0; popfl" : : "r"(f) : "cc", "memory")
#endif
static u32 cold_step(void) { return game_time_initialized() ? (u32)game_time_get() & 0xffffff : 0; }
/* from the game's thread and from the reading thread */
static void cold_note(int kind, u32 high, u32 a, u32 b)
{
	struct cold_event *e;
	u32 f, at = COLD_CLOCK_NOW;
	if (!p8) return;
	COLD_CLI(f);
	e = &p8->ring[cold_in & (COLD_RING - 1)];
	e->at = at;
	e->what = (u32)kind | high << 8;
	e->a = a;
	e->b = b;
	cold_in++;
	COLD_STI(f);
}
static u32 cold_20us(u32 cycles)
{
	cycles /= 20 * MHZ;
	return cycles > 65535 ? 65535 : cycles;
}
/* kind: animation (key: its address) or model (address + level of detail). An event only for the first use and after a pause */
__attribute__((noinline, cold)) static void cold_use(int kind, u32 key)
{
	u32 h = key * 2654435761u >> 21, i, last, t = 0;
#ifdef COLD_PC
	if (!p8)
	{
		p8 = port_tool_memory(sizeof *p8);
		memset(p8, 0, sizeof *p8);
	}
	cold_now = COLD_CLOCK_NOW;
	p8->out.h.uses = cold_uses + 1;
	p8->out.h.in = cold_in;
	p8->out.h.at = cold_now;
#endif
	if (!p8 || !cold_now) return;
	if (!(++cold_uses & 15)) t = tsc();
	for (i = 0; i < 32; i++, h = (h + 1) & (COLD_TABLE - 1))
	{
		if (p8->table[h].key == key)
		{
			last = p8->table[h].last;
			p8->table[h].last = cold_now;
			if (cold_now - last > COLD_GAP) cold_note(kind, cold_step(), key, last);
			break;
		}
		if (!p8->table[h].key)
		{
			p8->table[h].key = key;
			p8->table[h].last = cold_now;
			cold_note(kind, cold_step(), key, 0);
			break;
		}
	}
	if (i == 32) cold_full++;
	if (t) cold_cycles += tsc() - t; /* of every 16th */
}
__attribute__((noinline, cold)) static void cold_created(int type, u32 definition, u32 graph)
{
	if (type > 2 && (graph & 0xffff) == 0xffff) return; /* 0 biped, 1 vehicle, 2 weapon; others only with animations */
	cold_note(COLD_CREATED, cold_step(), (definition & 0xffff) | (u32)type << 16, graph & 0xffff);
}
struct cold_tag {
	u32 group, parents[2];
	long index;
	char *name;
	void *base;
	u32 unused[2];
};
extern struct cold_tag *global_tag_instances; /* cache_files.h */
/* the reads of the game: asked for, given to the disk, done */
__attribute__((noinline, cold)) static void cold_asked(int request, long tag)
{
	u32 group = tag != -1 && global_tag_instances ? global_tag_instances[tag & 0xffff].group : 0;
	if (p8)
	{
		p8->issued[request] = 0;
		p8->from[request] = group == 0x6269746d /* bitm */ ? 1 : group == 0x736e6421 /* snd! */ ? 2 : 0;
	}
}
__attribute__((noinline, cold)) static void cold_issued(int request)
{
	if (p8) p8->issued[request] = tsc() | 1;
}
/* in the reading thread, before the reader is told */
__attribute__((noinline, cold)) static void cold_done(int request, u32 asked, u32 place, u32 bytes, void volatile *flag, int others)
{
	u32 now = tsc(), issued;
	if (!p8 || !(issued = p8->issued[request])) return;
	p8->issued[request] = 0;
	if ((u8 volatile *)flag >= cold_flag && (u8 volatile *)flag < cold_flag + COLD_PIECES)
	{
		if (--cold_left) return;
		cold_note(COLD_TEST, cold_place >> 9, cold_bytes >> 9 | cold_20us(issued - asked) << 16,
			cold_20us(now - cold_began) | (u32)(cold_pattern | (cold_saving | port_stall_busy) << 2) << 16 | (u32)cold_others << 24);
		return;
	}
	cold_note(COLD_READ, place >> 9, (bytes >> 9 > 65535 ? 65535 : bytes >> 9) | cold_20us(issued - asked) << 16,
		cold_20us(now - issued) | (u32)p8->from[request] << 16 | (u32)(others > 255 ? 255 : others) << 24);
}
short cache_file_read(long, long, long, void *, unsigned char *, unsigned char);
int port_probe_map(char *name, u32 *size, u32 *tags, u32 *tags_size);
u32 port_probe_hole(u32 *start);
/* the level's section is about to be loaded, perhaps over the hole: no test read may still be writing there */
__attribute__((noinline, cold)) static void cold_section(u32 place)
{
	int i;
	cold_note(COLD_MARK, cold_step(), COLD_SECTION, place);
	for (i = 0; cold_left > 0 && i < 5000; i++) Sleep(1);
	cold_quiet = 0;
}
static void cold_test(int every)
{
	static u8 const sizes[] = { 0, 2, 4, 0, 2, 6, 0, 2, 4, 0, 2, 8, 0, 4, 2 }; /* 4 KB << this */
	static u32 turn, seed = 12345, end;
	u32 file, tags, tags_size, hole, start, piece, size, from, room;
	char name[16];
	int n, i;
	if (cold_left > 0)
	{
		cold_quiet = 0;
		return;
	}
	if (++cold_quiet < (u32)every || !game_time_initialized() || !port_probe_map(name, &file, &tags, &tags_size)) return;
	hole = port_probe_hole(&start);
	size = 4096u << sizes[(turn >> 2) % sizeof sizes];
	piece = hole > 0x100000 ? 0x100000 : hole & ~4095u;
	if (piece > size) piece = size;
	if (!piece || (size + piece - 1) / piece > COLD_PIECES)
	{
		turn = (turn | 3) + 1;
		return;
	} /* no room for this size here */
	seed = seed * 1664525 + 1013904223;
	cold_pattern = turn & 1 ? 1 : turn & 2 ? 2 : 0; /* somewhere in the file, right behind that, somewhere in the tags, right behind that */
	from = cold_pattern == 2 ? tags : 4096;
	room = cold_pattern == 2 ? tags_size : file - 4096;
	if (room < size + 8192 || file < size + 8192)
	{
		turn = (turn | 3) + 1;
		return;
	}
	cold_place = cold_pattern == 1 ? end : (from + (seed >> 8) % ((room - size) >> 12) * 4096) & ~4095u;
	if (cold_place + size > file) cold_place = 4096;
	turn++;
	end = cold_place + size;
	cold_bytes = size;
	n = (size + piece - 1) / piece;
	cold_others = port_disk_reads() > 255 ? 255 : port_disk_reads();
	cold_saving = port_stall_busy;
	cold_left = n;
	cold_began = tsc();
	cold_quiet = 0;
	for (i = 0; i < n; i++)
		cache_file_read(-1, cold_place + i * piece, piece, (void *)start, (unsigned char *)&cold_flag[i],
			0); /* more than one piece: over each other, only the time counts */
}
/* after every picture, while the option is on and once after */
__attribute__((noinline, cold)) static void cold_picture(void)
{
	static u32 clock, saves, step, idle;
	static char map[16];
	char name[16];
	u32 a, b, c, n, i, now;
	int on = COLD_ON;
	if (!p8)
	{
		if (cold_failed) return;
		if (!(p8 = port_tool_memory(sizeof *p8)))
		{
			cold_failed = 1;
			port_log("probe8: no memory");
			return;
		}
	}
	now = COLD_CLOCK_NOW;
	if (on && !cold_was)
	{
		memset(p8->table, 0, sizeof p8->table);
		memset(p8->issued, 0, sizeof p8->issued);
		memset(map, 0, sizeof map);
		cold_in = cold_out = cold_cycles = cold_uses = cold_pictures = cold_full = 0;
		cold_run++;
		saves = 0;
		clock = 0;
		step = 0;
	}
	cold_was = on;
	cold_pictures++;
	if (on)
	{
		memset(name, 0, sizeof name);
		if (!port_probe_map(name, &a, &b, &c)) name[0] = 0;
		if (memcmp(name, map, sizeof map))
		{
			memset(p8->table, 0, sizeof p8->table);
			memcpy(map, name, sizeof map);
			cold_note(COLD_MARK, cold_step(), name[0] ? COLD_OPENED : COLD_CLOSED, 0);
		}
		cold_now = now;
		n = cold_step();
		if (n + 1 < step) cold_note(COLD_MARK, n, COLD_STEP_BACK, step);
		step = n;
		if ((port_stall_busy != 0) != saves)
		{
			saves = port_stall_busy != 0;
			cold_note(COLD_MARK, n, saves ? COLD_SAVE_BEGINS : COLD_SAVE_ENDS, port_stall_saves[6]);
		}
		if (now - clock > COLD_GAP)
		{
			clock = now;
			cold_note(COLD_CLOCK, n, g_free_kb, port_probe_hole(&a) >> 10);
		}
		if (on & 2) cold_test(on >> 8 ? on >> 8 : 3);
	}
	else
		cold_now = 0;
	if (cold_in == cold_out && on && ++idle < 16) return;
	idle = 0;
	n = cold_in - cold_out;
	if (n > COLD_RING)
	{
		cold_out = cold_in - COLD_RING;
		n = COLD_RING;
	}
	if (n > COLD_SEND) n = COLD_SEND;
	for (i = 0; i < n; i++) p8->out.e[i] = p8->ring[(cold_out + i) & (COLD_RING - 1)];
	{
		struct cold_head *h = &p8->out.h;
		h->first = cold_out;
		h->count = n;
		h->in = cold_in;
		h->run = cold_run;
		h->ring = (u32)(unsigned long)p8->ring;
		h->table = (u32)(unsigned long)p8->table;
		h->at = now;
		h->step = cold_step();
		h->lost = cold_in > COLD_RING ? cold_in - COLD_RING : 0;
		h->option = on;
		h->cycles = cold_cycles;
		h->uses = cold_uses;
		h->pictures = cold_pictures;
		h->free_kb = g_free_kb;
		h->hole_kb = 0;
		h->table_full = cold_full;
		memcpy(h->map, map, 16);
	}
	cold_out += n;
	port_net_send(
		10, &p8->out, sizeof p8->out.h + n * sizeof(struct cold_event)); /* lost on the way: test_probe.py reads it out of the ring */
}
/* what the game calls. The test of the switch is here and not there: a branch more changes the shape of a function, and the compiler then
   throws its profile away (render_model became three times smaller and slower). The linker puts these in line afterwards */
void port_probe_use(int kind, u32 key)
{
	if (COLD_ON) cold_use(kind, key);
}
void port_probe_created(int type, u32 definition, u32 graph)
{
	if (COLD_ON) cold_created(type, definition, graph);
}
void port_probe_asked(int request, long tag)
{
	if (COLD_ON) cold_asked(request, tag);
}
void port_probe_issued(int request)
{
	if (COLD_ON) cold_issued(request);
}
void port_probe_done(int request, u32 asked, u32 place, u32 bytes, void volatile *flag, int others)
{
	if (COLD_ON || cold_left) cold_done(request, asked, place, bytes, flag, others);
}
void port_probe_section(u32 place)
{
	if (COLD_ON || cold_left) cold_section(place);
}
__attribute__((noinline)) static void port_probe_picture(void)
{
	if (COLD_ON || cold_was) cold_picture();
}
#ifdef COLD_PC
#undef port_tool_memory
#undef port_net_send
__attribute__((used)) short cold_read_at_once(long a, long b, long c, void *d, unsigned char *done, unsigned char e)
{
	*done = 1;
	return 0;
}
#endif
