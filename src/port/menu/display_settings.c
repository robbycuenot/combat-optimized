/* The player's display settings: kept on the hard drive, resolution and shape used from the next start on, the rest at once. */
#include "port/system/port.h"
#include "port/system/library.h"
#include "port/system/kernel.h"
void port_large_off(void);
typedef unsigned long u32;
#define EXP __stdcall
__declspec(dllimport) void EXP AvSendTVEncoderOption(void *, u32, u32, u32 *);
u32 EXP XLaunchNewImageA(char const *, void *);
u32 EXP GetTickCount(void);
void port_stall_finish(void);
unsigned char cache_files_precache_in_progress(void);
void cache_files_precache_map_end(void);
void port_clock_stock(void);
void port_log(char const *, ...);
int snprintf(char *, unsigned, char const *, ...);
int port_out_w = 1280, port_out_h = 720, port_screen_w = 1280, port_side;
float port_wide = 4.f / 3.f, port_view_wider = 1.f;
#ifdef PORT_PLAYER
/* 640x480 in 4:3, which every television knows, 60, full detail, the chip at its original speed: wider and faster are the player's choice.
   Up to 0.85.0 it was 16:9, with Stellar 854x480: some televisions show nothing then, and that was the first a player saw */
#define FIRST_SETTINGS { 1, 2, 0, 1, 0, 0, 0, 0 }
#else
#define FIRST_SETTINGS { 0, 0, 1, 1, 0, 0, 1, 0 }
#endif
#define SIZES 4
int port_set[PORT_SETTINGS] = FIRST_SETTINGS, port_running[2]; /* choices, see port.h; what this start uses */
static unsigned char const g_choices[PORT_SETTINGS] = { SIZES, 3, 2, 4, 3, 2, 2, 3, 2, 6 };
/* the count in the file stays at the first seven: older builds read them, and a file of theirs lacks only the last */
enum { OLD_SETTINGS = 7 };
struct file {
	u32 mark, count;
	int set[PORT_SETTINGS];
};
static void *file(int write)
{
	char *p = "\\Device\\Harddisk0\\Partition1\\halo-display.cfg";
	struct kernel_string s;
	struct kernel_object o;
	void *h;
	u32 io[2];
	int n = 0;
	while (p[n]) n++;
	kernel_name(&o, &s, p, n);
	return NtCreateFile(&h, write ? KERNEL_WRITE : KERNEL_READ, &o, io, 0, KERNEL_NORMAL, KERNEL_SHARE_READ,
			   write ? KERNEL_MAKE_NEW : KERNEL_OPEN, KERNEL_WAIT | KERNEL_FILE) < 0
		? 0
		: h;
}
/* DETAIL: 0 full, 1 dynamic (the governor in frame.c), 2 reduced: the usual phases always in blocks */
int port_auto(void) { return port_set[S_detail] == 1; }
void port_settings_apply(void)
{
	static float const wider[6] = { 1.f, 1.1984f, 1.4281f, 1.7020f, .6660f, .8245f }; /* tan 40, 45, 50, 25, 30 against tan 35 degrees. From 110 on the ends of the arms are seen */
	port_view_wider = wider[port_set[S_fov]];
	port_opt[O_block_phases] = port_set[S_detail] == 2 ? 0x10c71 : 0;
	port_opt[O_frame_counter] = port_set[S_fps];
	port_opt[O_draw_60] = port_set[S_smooth] == 1 && port_running[0] != 3;
	/* 1080 lines are sent 30 times per second: 20 does not come out even there, 15 does */
	port_opt[O_slow_rate] = port_set[S_smooth] < 2 ? 0 : port_set[S_smooth] == 3 || port_running[0] == 3 ? 15 : 20;
	port_opt[O_dynamic_detail] = port_auto();
	port_opt[O_thin_smoke] = port_set[S_smoke] ? 2 : 0;
	port_opt[O_gpu_clock] = port_set[S_clock] ? 32 : 28;
}
void port_settings_load(void)
{
	static int once;
	struct file f;
	u32 io[2];
	void *h;
	int i;
	if (once) return;
	once = 1;
	if ((h = file(0)))
	{
		if (NtReadFile(h, 0, 0, 0, io, &f, sizeof f, 0) >= 0 && io[1] >= 8 + 4 * OLD_SETTINGS && f.mark == 0x4F4C4148 &&
			f.count == OLD_SETTINGS)
		{
			if (f.set[S_film] == 2) f.set[S_film] = 1; /* up to r79: with 60 pictures per second */
			for (i = 0; i < (int)(io[1] - 8) / 4; i++)
				if (f.set[i] >= 0 && f.set[i] < g_choices[i]) port_set[i] = f.set[i];
		}
		NtClose(h);
	}
	if (port_set[S_shape] != 2)
		port_set[S_trial] = 0; /* only 4:3 DIRECT is ever tried. Up to r52 this place of the file held AUTOMATIC QUALITY for 480 lines: a 1
		                          there was taken for a trial, and the second start went to 4:3 */
	/* 4:3 DIRECT sends a mode the television may not know. Its first start is a trial (1, then 2); when the player never got anywhere with
	   it, the next start uses bars again */
	if (port_set[S_trial] == 2)
	{
		port_log("4:3 direct was never seen working: bars again");
		port_set[S_shape] = 1;
		port_set[S_trial] = 0;
		port_settings_save();
	}
	else if (port_set[S_trial] == 1)
	{
		port_set[S_trial] = 2;
		port_settings_save();
	}
	port_running[0] = port_set[S_size];
	port_running[1] = port_set[S_shape];
#ifndef PORT_PLAYER
	if (h)
#endif
		port_settings_apply();
	{
		static char const *const sizes[] = { "720p", "480p", "540p", "1080p" }, *const shapes[] = { "16:9", "4:3-bars", "4:3" };
		port_event('I', "settings", 0, "size=%s shape=%s fps_shown=%d fps=%d dynamic_detail=%d smoke=%d gpu_266=%d film=%d fov=%d file=%d", sizes[port_set[S_size] & 3],
			(unsigned)port_set[S_shape] < 3 ? shapes[port_set[S_shape]] : "?", port_set[2], port_opt[O_slow_rate] ? port_opt[O_slow_rate] : port_opt[O_draw_60] ? 60 : 30, port_set[4], port_set[5], port_set[6], port_set[8], port_set[S_fov] < 4 ? 70 + 10 * port_set[S_fov] : 10 + 10 * port_set[S_fov], h != 0);
	}
}
/* 4:3 DIRECT has a mode of its own at 720 and 540 lines, which a television may not know: chosen but not running yet, it has to prove
   itself at the next start */
static int direct_mode(void) { return port_set[S_shape] == 2 && (port_set[S_size] == 0 || port_set[S_size] == 2); }
int port_settings_restart_needed(void);
void port_settings_trial(void)
{
	if (!direct_mode())
		port_set[S_trial] = 0;
	else if (port_settings_restart_needed())
		port_set[S_trial] = 1;
}
/* the size that is really sent, as a choice of S_size: without Stellar 540 lines become 720, without the right cable all become 480 */
int port_size_shown(void) { return port_out_h == 480 ? 1 : port_out_h == 540 ? 2 : port_out_h == 1080 ? 3 : 0; }
void port_settings_save(void)
{
	struct file f = { 0x4F4C4148, OLD_SETTINGS };
	u32 io[2];
	void *h = file(1);
	int i;
	if (!h)
	{
		port_log("!display settings could not be saved");
		return;
	}
	for (i = 0; i < PORT_SETTINGS; i++) f.set[i] = port_set[i];
	NtWriteFile(h, 0, 0, 0, io, &f, sizeof f, 0);
	NtFlushBuffersFile(h, io);
	NtClose(h);
}
void port_settings_proven(void)
{
	if (port_set[S_trial] == 2)
	{
		port_set[S_trial] = 0;
		port_settings_save();
	}
}
int port_settings_restart_needed(void) { return port_set[S_size] != port_running[0] || port_set[S_shape] != port_running[1]; }
/* starts this same file again; its name comes from the kernel (build/mkxbe.py adds XeImageFileName to the game's list of kernel functions)
 */
void port_restart_as(char const *file) /* a program in the game's folder */
{
	char path[128];
	snprintf(path, sizeof path, "D:\\%s", file);
	port_set[S_trial] = direct_mode();
	port_settings_save();
	port_stall_finish(); /* a checkpoint is still being written behind the game */
	port_event('I', "session.end", 0, "reason=restart next=\"%s\"", file);
	if (cache_files_precache_in_progress())
		cache_files_precache_map_end(); /* as clean_up_for_image_launch does: nothing may still be written when the console starts again */
	port_clock_stock();
	port_large_off();
	port_log("!restart failed: %u", XLaunchNewImageA(path, 0));
}
void port_settings_restart(void)
{
	struct kernel_string *n = XeImageFileName;
	char file[96];
	int i, at = 0;
	if (!n->text || !n->length)
	{
		port_log("no name to start again");
		return;
	}
	for (i = 0; i < n->length; i++)
		if (n->text[i] == '\\') at = i + 1;
	snprintf(file, sizeof file, "%.*s", n->length - at, n->text + at);
	port_restart_as(file);
}
void port_flush_file(void *h)
{
	u32 io[2];
	NtFlushBuffersFile(h, io);
}
/* No picture after a change? BACK and the right stick pressed in, held for 5 seconds anywhere in the game: all settings go back and the game
   starts again. The game uses each of them (scores, scope), but nobody holds both for that long. 480 lines in 4:3 is what the original sends to every television; 16:9 may be
   a mode only some know (854x480). Called whenever the controllers are read */
void port_settings_rescue(int held)
{
	static int const safe[PORT_SETTINGS] = { 1, 2, 0, 1, 0, 0, 0, 0, 0, 0 };
	static u32 since, last;
	u32 now = GetTickCount();
	int i, other = 0;
	if (!held || now - last > 1000) since = now; /* let go, or nobody looked for a while */
	last = now;
	if (!held || now - since < 5000) return;
	since = now;
	for (i = 0; i < PORT_SETTINGS; i++) other |= port_set[i] != safe[i];
	if (!other && port_running[0] == 1 && port_running[1] == 2) return; /* nothing safer to go to */
	for (i = 0; i < PORT_SETTINGS; i++) port_set[i] = safe[i];
	port_log("display settings: back to the safest, asked for with the buttons");
	port_settings_restart();
}
/* a line of Direct3D's table of modes */
enum { MODE_ROWS = 191, MODE_16_9 = 0x10000000 /* in the number: without it a television squeezes the picture to 4:3 */ };
struct mode_row {
	u32 flags;
	unsigned short w, h;
	u32 mode;
};
/* True widescreen 480 lines: 854x480, and 960x540, a half of 1080 lines and a quarter of 2160 each way. The console's own system software
   has no such mode, but Stellar's has; the game's Direct3D only needs a line for it in its table of modes. The mode's number is looked up
   in Stellar's own list {number, width, height, Hz}, so another version of it, or none, does no harm. */
__declspec(dllimport) unsigned char EXP MmIsAddressValid(void *);
int port_mode_wide(u32 caps, int w, int h)
{
	struct mode_row *r = (struct mode_row *)D3D_DISPLAY_MODES;
	u32 a = *AV_SET_DISPLAY_MODE & ~0xFFFu, end = a + 0x40000, mode = 0, cr0, eflags;
	int i;
	for (i = 0; i < MODE_ROWS; i++)
		if ((r[i].flags & 0xFFFF) == (caps & 0xFFFF) && r[i].w == w && r[i].h == (h + 15 & ~15))
			return 1; /* done already: the game chooses its mode twice */
	for (; a < end && !mode; a += 0x1000)
	{
		u32 const *p = (u32 const *)a;
		if (!MmIsAddressValid((void *)a) || !MmIsAddressValid((void *)(a + 0x1000))) continue;
		for (i = 0; i < 1024; i++)
			if (p[i + 1] == (u32)w && p[i + 2] == (u32)h && p[i + 3] == 60 && p[i] >> 24 == 0x88)
			{
				mode = p[i];
				break;
			}
	}
	if (!mode)
	{
		port_log("%dx%d: not offered by this console", w, h);
		return 0;
	}
	for (i = 0; i < MODE_ROWS; i++, r++)
		if ((r->flags & 0xFFFF) == (caps & 0xFFFF) && r->flags & 0x10000 && r->w == 720 && r->h == 480 && r->mode == 0x88080801)
		{
			cr0 = write_protection_off(&eflags);
			*(unsigned short volatile *)&r->w = w;
			*(unsigned short volatile *)&r->h = h + 15 & ~15;
			*(u32 volatile *)&r->mode = mode | (w * 3 > h * 4 ? MODE_16_9 : 0);
			write_protection_back(cr0, eflags);
			port_log("%dx%d: mode %08X", w, h, mode);
			return 1;
		}
	port_log("%dx%d: no line for it", w, h);
	return 0;
}

/* 640x480 and 1280x720: the system software of Stellar puts modes of its own in the place of these two. It takes the shape of 640x480 from
   the console's setting, but our picture is 4:3. So we say the shape ourselves. The game sets its mode twice; the second time we ask which
   mode the first became, and take that one with the right bit. The bit cannot be added to the standard number: Stellar would not know it
   any more. Without Stellar the standard number stays */
void port_mode_shape(u32 caps, int w, int h)
{
	struct mode_row *r = (struct mode_row *)D3D_DISPLAY_MODES;
	static int again;
	u32 standard = h == 480 ? 0x88070701 : 0x880B0A02, mode = 0, was, cr0, eflags;
	int i, n = 0;
	if (!again++) return; /* the mode on now is not ours yet */
	if (CHIP_REGISTER(CHIP_DOTS) + 1 != (u32)w || CHIP_REGISTER(CHIP_LINES) + 1 != (u32)h) return; /* the size the chip sends */
	AvSendTVEncoderOption((void *)0xFD000000, 13, 0, &mode); /* 13: which mode is on */
	if ((mode & ~MODE_16_9) == standard || mode >> 30 != 2) return;
	was = mode;
	mode = w * 3 > h * 4 ? mode | MODE_16_9 : mode & ~MODE_16_9;
	for (i = 0; i < MODE_ROWS; i++, r++)
		if ((r->flags & 0xFFFF) == (caps & 0xFFFF) && r->w == w && r->h == h && r->mode == standard)
		{
			cr0 = write_protection_off(&eflags);
			*(u32 volatile *)&r->mode = mode;
			write_protection_back(cr0, eflags);
			n++;
		}
	port_log("%dx%d: mode %08X, was %08X, %d lines", w, h, mode, was, n);
}
