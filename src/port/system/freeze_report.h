/* The picture stands still for 15 seconds: where everything waits goes to the log, once. Nothing is ended or started again: a slow disk may
   look the same, and then "freeze.over" follows. The thread that writes the log and the checkpoints looks once a second
   (disk/checkpoint.h), so this needs no thread of its own. Once a minute it notes how the pictures came. */
extern int port_pictures;
struct port_picture_pace port_picture_pace; /* filled at the end of each picture, port_frame_end */
static unsigned long *freeze_main; /* the game's thread, as the kernel keeps it */
static unsigned long freeze_program; /* the end of our program in memory */
enum { FREEZE_AFTER = 15000, PACE_EVERY = 60000 };
static void freeze_start_now(void)
{
	unsigned long *t;
	/* clang-format off */
	__asm { mov eax, fs:[0x28]
		mov t, eax } /* the thread that is running */
	/* clang-format on */
	freeze_main = t;
	freeze_program = 0x10000 + *(unsigned long *)0x1010C; /* SizeOfImage */
}
static void port_freeze_start(void) { freeze_start_now(); }
/* everything on the thread's stack that may be an address in the program or the kernel, the innermost first */
static void freeze_stack(unsigned long *t)
{
	unsigned long *p = (unsigned long *)t[9], *e = (unsigned long *)t[7];
	char b[260];
	int n, k = 0;
	port_event('E', "freeze.thread", 0, "stack=%08X end=%08X limit=%08X state=%08X,%08X,%08X,%08X", p, e, t[8], t[0x58 / 4], t[0x5c / 4],
		t[0x60 / 4], t[0x64 / 4]);
	for (n = 0; p < e && n < 160 && there(p, 1); p++)
		if ((*p >= 0x11000 && *p < freeze_program) || (*p >= 0x80010000 && *p < 0x80040000))
		{
			k += snprintf(b + k, sizeof b - k, "%s%X", k ? "," : "", *p);
			n++;
			if (k > 220)
			{
				port_event('E', "freeze.stack", 0, "addrs=%s", b);
				k = 0;
			}
		}
	if (k) port_event('E', "freeze.stack", 0, "addrs=%s", b);
}
/* where the graphics chip stands: errors it reported, the command that failed, how far it has read, the commands around that place */
static void freeze_chip(void)
{
	unsigned long get = CHIP_REGISTER(0x003244), put = CHIP_REGISTER(0x003240), *w;
	int i;
	port_event('E', "freeze.chip", 0, "read=%08X written=%08X state=%08X cache=%08X,%08X flip=%08X,%08X,%08X", get, put, CHIP_REGISTER(0x003228),
		CHIP_REGISTER(0x003210), CHIP_REGISTER(0x003270), CHIP_REGISTER(0x400950), CHIP_REGISTER(0x400954), CHIP_REGISTER(0x400958));
	port_event('E', "freeze.chip_errors", 0, "intr=%08X source=%08X status=%08X trap=%08X data=%08X,%08X fifo=%08X master=%08X pfifo=%08X",
		CHIP_REGISTER(0x400100), CHIP_REGISTER(0x400108), CHIP_REGISTER(0x400700), CHIP_REGISTER(0x400704), CHIP_REGISTER(0x400708),
		CHIP_REGISTER(0x40070c), CHIP_REGISTER(0x400720), CHIP_REGISTER(0x000100), CHIP_REGISTER(0x002100));
	if (D3D_DEVICE)
	{	/* the count the chip writes when it has finished a piece of work, and the next one the game will ask for. Read again after emptying the processor's cache: an old copy there would show */
		unsigned long volatile *count = &D3D_CHIP_TIME;
		unsigned long first = *count, again;
		__asm__ volatile("wbinvd" : : : "memory");
		again = *count;
		port_event('E', "freeze.chip_count", 0, "written=%08X again=%08X next=%08X at=%08X commands_at=%08X mhz=%08X", first, again, D3D_NEW_TIME, (unsigned long)count, D3D_DEVICE[0],
			CHIP_REGISTER(0x680500));
	}
	port_event('E', "freeze.chip_target", 0, "colour=%08X depth=%08X pitch=%08X format=%08X clip=%08X,%08X", CHIP_REGISTER(0x400828),
		CHIP_REGISTER(0x40082c), CHIP_REGISTER(0x400858), CHIP_REGISTER(0x400804), CHIP_REGISTER(0x4019b4), CHIP_REGISTER(0x4019b8));
	if (get > 0x10000 && get < 0x3fff000)
		for (w = (unsigned long *)(0x80000000 | get & ~31ul) - 24, i = 0; i < 6; i++, w += 8)
			if (there(w, 8)) log_words('E', "freeze.commands", w);
}
/* called about once a second by the thread of disk/checkpoint.h */
void port_freeze_look(void)
{
	static int seen = -1, told;
	static unsigned long since, minute;
	unsigned long now = GetTickCount(), m[9] = { sizeof m };
	if (!freeze_main) return;
	if (seen != port_pictures)
	{
		if (told) port_event('W', "freeze.over", 0, "still_ms=%lu", now - since);
		seen = port_pictures;
		since = now;
		told = 0;
	}
	else if (!told && now - since >= FREEZE_AFTER)
	{
		int direct = port_stall_direct;
		told = 1;
		MmQueryStatistics(m);
		port_stall_direct = port_log_report = 1;
		port_stall_rest();
		port_event('E', "freeze", 0, "still_ms=%lu pictures=%d step=%d free_kb=%lu pool_pages=%lu cache_pages=%lu", now - since, port_pictures,
			log_step(), m[2] * 4, m[5], m[7]);
		freeze_stack(freeze_main);
		freeze_chip();
		port_event('E', "freeze.end", 0, "");
		port_stall_direct = direct;
		port_log_report = 0;
	}
	if (!minute) minute = now;
	if (now - minute >= PACE_EVERY && !told)
	{
		struct port_picture_pace p = port_picture_pace;
		port_picture_pace.reset = 1;
		MmQueryStatistics(m);
		port_event('I', "pace", 0, "seconds=%lu pictures=%lu over_20ms=%lu over_40ms=%lu over_100ms=%lu worst_ms=%lu step=%d free_kb=%lu",
			(now - minute) / 1000, p.pictures, p.over[0], p.over[1], p.over[2], p.worst / 1000, log_step(), m[2] * 4);
		minute = now;
	}
}
