/* Frame profiler (CPU by time stamp counter, GPU by the chip's own report time stamps) and a debug link over the network.
   The link sits below the console library's IP layer: plain UDP on port 9111, answered straight to whoever sent the last packet.
   Development builds only. */
#include <stdarg.h>
#include "port/system/port.h"
#include "port/system/library.h"
#include "port/system/processor.h"
#include "port/world/scene_savings.h"
#define EXP __stdcall
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
__declspec(dllimport) void *EXP MmAllocateContiguousMemoryEx(u32, u32, u32, u32, u32);
__declspec(dllimport) long EXP MmQueryStatistics(u32 *);
__declspec(dllimport) long EXP NtAllocateVirtualMemory(void **, u32, u32 *, u32, u32);
/* tables only the measuring tools need: asked for at the first use, not part of the game (0: no memory, then nothing is noted) */
static void *port_tool_memory(u32 size)
{
	void *p = 0;
	return NtAllocateVirtualMemory(&p, 0, &size, 0x3000, 4) < 0 ? 0 : p;
}
__declspec(dllimport) u8 EXP KeRaiseIrqlToDpcLevel(void);
__declspec(dllimport) void __fastcall KfLowerIrql(u8);
int _vsnprintf(char *, unsigned, char const *, va_list);
int snprintf(char *, unsigned, char const *, ...);
void *memcpy(void *, void const *, unsigned);
void *memset(void *, int, unsigned);
int memcmp(void const *, void const *, unsigned);
unsigned strlen(char const *);
void port_log(char const *, ...);
#define MHZ port_mhz /* clocks of the processor in a microsecond */
#define tsc processor_clock
unsigned long EXP GetTickCount(void);
/* 733 in every console as it was sold; some have a faster processor put in, up to 1400. Measured once at the start, against the kernel's
   milliseconds, which do not depend on it */
int port_mhz = 733;
void port_processor_measure(void)
{
	u32 from = GetTickCount(), to, t;
	int n;
	while ((to = GetTickCount()) == from);
	from = to;
	t = tsc();
	while ((to = GetTickCount()) - from < 20);
	n = (tsc() - t) / ((to - from) * 1000);
	if (n < 700 || n > 770) port_mhz = n < 300 ? 733 : n;
	port_event('I', "system.processor", 0, "mhz=%d", n);
}
/* The game keeps its time by counting refreshes of the screen, 60 per second. 1920x1080 progressive has 30. Measured, over half a second to
   two; changed when two in a row say so. By the kernel's milliseconds: by the processor's clocks one of 1000 MHz or more gave 30 for 60,
   and the game ran twice as fast */
int port_refresh = 60;
void port_refresh_measure(long count)
{
	static u32 since;
	static long from;
	static int last;
	u32 now = GetTickCount(), t = now - since;
	int n;
	if (since && t < 500) return;
	if (since && t < 2000)
	{
		n = (count - from) * 1000 < (long)t * 45 ? 30 : 60;
		if (n == last && n != port_refresh) port_log("the screen takes %d pictures per second", n);
		if (n == last) port_refresh = n;
		last = n;
	}
	since = now | 1;
	from = count;
}
int port_tight = 1, port_tight_pictures;
#include "port/memory/idle_memory.h"
/* what a switch is when the game starts; not named: 0. The list with what each one does is docs/options.md */
int port_opt[256] = {
	[O_frame_counter] = 1,
	[O_gpu_timing] = 1,
	[O_hard_mipmaps] = 1,
	[O_block_depth_bias] = 4,
	[O_draw_60] = 1,
	[O_present_early] = 1,
	[O_no_color_clear] = 1,
	[O_skip_empty_maps] = 1,
	[O_cloud_layers] = 4,
	[O_sprite_depths] = 4,
	[O_fog_screen_once] = 1,
	[O_unread_pictures] = 7,
	[O_block_sharpness] = 4,
	[O_merged_reflection_masks] = 1,
	[O_effect_alpha_cut] = 1,
	[O_present_at_once] = 1,
	[O_sky_last] = 1,
	[O_shadow_least_pixels] = 30,
	[O_large_pages] = 1,
	[O_gpu_clock] = 32,
	[O_fan_speed] = 75,
	[O_trimmed_sprites] = 1,
	[O_short_vertex_programs] = 2,
	[O_unused_surf] = 1,
	[O_same_part_state] = 1,
	[O_unused_pose] = 1,
	[O_corner_lists] = 1,
	[O_gpu_lead] = 1,
	[O_unused_0] = 1,
	[O_unused_1] = 1,
	[O_unused_2] = 1,
	[O_unused_3] = 1,
	[O_unused_4] = 1,
	[O_unused_5] = 1,
	[O_unused_6] = 1,
	[O_same_model_state] = 1,
	[O_light_rectangles] = 1,
	[O_short_shadow_shader] = 1,
	[O_parts_out_of_view] = 1,
	[O_parts_under_fog] = 1,
	[O_short_model_programs] = 1,
	[O_two_sides_at_once] = 1,
	[O_short_shadow_programs] = 1,
	[O_no_plain_detail_map] = 1,
	[O_fogless_walls] = 1,
	[O_merged_unlit_masks] = 1,
	[O_short_full_model_shader] = 3,
	[O_late_clear] = 1, [O_scope_blur] = 3, [O_light_curve] = 1, [O_light_lists] = 3, [O_snow_pieces] = 400,
	[O_crowd_ground] = 1, [O_near_briefs] = 1, [O_script_sweep] = 1, [O_late_poses] = 1, [O_crowd_lights] = 1, [O_limp_packs] = 1,
	[O_many_bodies] = 127, [O_smoke_at_eye] = 2, [O_short_tint] = 1, [O_sight_bundle] = 1, [O_sight_briefs] = 1, [O_lazy_positions] = 1,
	[O_quick_lists] = 1, [O_shadow_boxes] = 1, [O_long_lists] = 1, [O_calm_wall_order] = 8,
	[O_flashlight_walls] = 3,
	[O_model_order] = 1,
	[O_wall_order] = 2,
	[O_tight_light_rectangles] = 1,
	[O_sprites_out_of_view] = 1,
	[O_film_bars] = 1,
	[O_start_nodes] = 1,
	[O_surface_spheres] = 1,
	[O_program_slots] = 1,
	[O_kept_triangles] = 1,
	[O_still_objects] = 7,
	[O_fast_tree_walk] = 1,
	[O_blended_mipmaps] = 15,
	[O_block_phases_step2] = 0x13ff9,
	[O_block_phases_step3] = 0x13ff9,
	[O_unused_calmgov] = 1,
	[O_block_corrections] = 3,
	[O_shadow_placement] = 1,
	[O_known_state] = 31,
	[O_fog_by_depth] = 1,
	[O_unseen_dots] = 127,
	[O_smoke_depth] = 1,
	[O_background_checkpoint] = 3,
	[O_background_log] = 1,
	[O_light_triangles] = 3,
	[O_shadow_model_detail] = 20,
	[O_tight_from] = 165,
	[O_line_of_sight] = 1,
	[O_kept_sound_lines] = 1,
	[O_kept_ear_filters] = 1,
	[O_scene_savings] = 15,
	[O_window_savings] = 63,
	[O_program_reuse] = 7,
	[O_kept_ground_tree] = 1,
	[O_packed_spheres] = 1,
	[O_batched_particles] = 1,
	[O_effect_runs] = 1,
	[O_particle_update] = 1,
	[O_model_sending] = 7,
	[O_scenery_tail] = 1,
	[O_packed_sight_spheres] = 1,
	[O_short_path_search] = 1,
	[O_aim_targets] = 1,
	[O_kept_ground_answers] = 3,
	[O_moving_lights] = 3,
	[O_shadow_surfaces] = 7,
	[O_hidden_models] = 1,
	[O_slim_corners] = 2,
	[O_idle_memory] = 3,
	[O_third_buffer] = 225,
	[O_two_corner_buffers] = 1,
	[O_packed_bsp] = 1,
	[O_texture_pieces] = 3,
	[O_one_tile_1080] = 1,
	[O_flat_mirrors] = 520, [O_one_screen_1080] = 1, [O_texture_room] = 1, [O_second_screen_1080] = 1,
	[O_wait_log] = 1,
	[O_quiet_disk] = 1,
	[O_sharp_pictures] = 15,
	[O_softer_textures] = 3,
	[O_level_cache] = 1,
	[O_idle_pages] = 3,
	[O_hidden_search] = 1,
	[O_point_starts] = 15,
	[O_decal_room] = 1,
	[O_flat_rays] = 1,
	[O_lean_ground] = 1,
	[O_black_dots] = 1,
	[O_contrails_out_of_view] = 1,
	[O_list_rings] = 1,
	[O_model_groups] = 1,
	[O_kept_view] = 1,
	[O_few_part_looks] = 1,
	[O_unread_scenery] = 1,
	[O_unit_spots] = 1,
	[O_new_sound_lines] = 3,
};
#include "port/system/stall_log.h"

/* ---- stamps: when a phase began. The processor notes its own clock, the chip writes its time into a report when it gets there. The
   reports of a picture are read SLOTS - 1 pictures later */
enum { SLOTS = 4, STAMPS = 160 }; /* four players need more than a hundred */
struct report {
	volatile u32 lo, hi, value, status;
};
static struct report *g_reports;
static struct slot {
	u8 id[STAMPS];
	int n, passed;
	u32 cpu[NUMBER_OF_PORT_PHASES];
	u32 tick, us;
} g_slot[SLOTS];
static int g_cur, g_phase;
static u32 g_last, g_frame_start;
static struct {
	u32 frames, us, cpu_us, gpu_us, worst;
} g_sum;
static struct {
	int fps10, ms10, cpu10, gpu10, worst;
} g_shown;
static u32 g_free_kb;

/* the processor's own event counter, O_test_cpu_events = event | unit << 8: port_counted[0] in the game's steps, [1] in drawing; [2], [3]
   the cycles there */
unsigned long long port_counted[4];
static u32 rdpmc(void)
{
	u32 a, d;
	__asm__ volatile("rdpmc" : "=a"(a), "=d"(d) : "c"(0));
	return a;
}
static void count_events(u32 cycles)
{
	static int was;
	static u32 last;
	u32 v;
	int k;
	if (was != port_opt[O_test_cpu_events])
	{
		was = port_opt[O_test_cpu_events];
		v = was ? was | 0x430000 : 0;
		__asm__ volatile("wrmsr" : : "c"(0x186 /* event select 0 */), "a"(v), "d"(0));
		memset(port_counted, 0, sizeof port_counted);
		last = rdpmc();
		return;
	}
	if (!was) return;
	k = g_phase == P_simulate ? 0 : g_phase >= P_render_setup && g_phase < P_wait && g_phase != P_overlay ? 1 : -1;
	v = rdpmc();
	if (k >= 0)
	{
		port_counted[k] += v - last;
		port_counted[k + 2] += cycles;
	}
	last = v;
}
/* Nobody measures: only the governor wants to know how long the graphics chip took. That needs the stamps at both ends of the drawing (the
   first, P_wait, P_scale, P_overlay), not the thirty between. Worked out once per picture, in port_frame_end. */
#include "port/system/wait_log.h"
static int g_few;
static void port_stall_between(void);
void port_stamp(int id)
{
	struct slot *s = &g_slot[g_cur];
	u32 now = tsc();
	count_events(now - g_last);
	if (id == P_loop && port_opt[O_stall_log]) port_stall_between();
	s->cpu[g_phase] += now - g_last;
	g_last = now;
	g_phase = id;
	port_phase(id);
	if (id < P_render_setup || id > P_wait || !port_opt[O_gpu_timing] || s->passed >= STAMPS || !D3D_DEVICE || !*D3D_DEVICE) return;
	s->passed++;
	if (g_few && s->n && id < P_wait && id != P_scale && id != P_overlay && s->passed < STAMPS)
		return; /* the last one there is room for ends the measured time (split screen) */
	if (!g_reports)
	{
		g_reports = MmAllocateContiguousMemoryEx(sizeof(struct report) * STAMPS * SLOTS, 0, 0xffffff, 0, 0x204); /* the chip's report window is the first 16 MB */
		if (!g_reports)
		{
			port_opt[O_gpu_timing] = 0;
			port_log("!no memory for GPU time stamps");
			return;
		}
	}
	{
		struct report *r = &g_reports[g_cur * STAMPS + s->n];
		u32 *p;
		r->status = 0xffffffff;
		s->id[s->n++] = id;
		p = D3D_START_PUSH(D3D_DEVICE);
		p[0] = CHIP_COMMAND(CHIP_REPORT, 1);
		p[1] = 0x01000000 | ((u32)r & 0xffffff);
		*D3D_DEVICE = (u32)(p + 2);
	}
	if (id == P_wait) D3D_KICK_PUSH_BUFFER(); /* the game waits here with its last commands unsent */
}

/* from here on the time belongs to another phase; the chip is not asked */
static void phase_only(int id)
{
	u32 now = tsc();
	g_slot[g_cur].cpu[g_phase] += now - g_last;
	g_last = now;
	g_phase = id;
}

/* ---- network. PORT_PLAYER, the build for players (build.sh), has no debug link, no commands, no bot and no benchmark */
extern void (*volatile port_update_receive)(u8 const *frame, int size);		/* port/update/update.c */
#ifdef PORT_PLAYER
void port_net_send(int type, void const *d, int n) {}
void port_net_log(char const *s, int n) {}
#define PORT_LISTENED 0
struct packet {
	u8 *data;
	u16 len, flags;
};
/* replaces the call to CXnEnet::EnetRecv in the receive interrupt (see mkxbe.py): while the update page is open its network sees every frame too */
void __fastcall port_enet_recv(void *net, int edx, struct packet *p, u32 type)
{
	void (*look)(u8 const *, int) = port_update_receive;
	if (look) look(p->data - 14, p->len + 14);
	((void (__fastcall *)(void *, int, struct packet *, u32))0x1b404b)(net, 0, p, type);
}
#else
#define PORT_LISTENED g_peer.known
struct packet {
	u8 *data;
	u16 len, flags;
	struct packet *next;
	void(__fastcall *done)(void *, int, struct packet *);
};
enum { TX = 12, FRAME = 1500 };
static struct tx {
	struct packet p;
	volatile long busy;
	u8 buf[14 + FRAME];
} g_tx[TX];
static struct {
	u8 mac[6], ip[4], port[2];
	volatile int known;
} g_peer;
static u8 const g_ip[4] = { PORT_IP };
#define UDP_PORT 9111
static char g_cmd[8][64];
static volatile unsigned g_cmd_in, g_cmd_out;
#define NET (*(u8 **)0x262A78) /* the console library's network: g_pXnSock; our own card's address is at NET_CARD */
#define NET_CARD (NET + 0x1c0)
#define XNET_SEND ((void(__fastcall *)(void *, int, struct packet *, u32))0x1b3fe9) /* CXnEnet::EnetXmit */
#define XNET_RECEIVE ((void(__fastcall *)(void *, int, struct packet *, u32))0x1b404b) /* CXnEnet::EnetRecv */
static void __fastcall tx_done(void *net, int edx, struct packet *p) { ((struct tx *)p)->busy = 0; }
static struct tx *tx_get(void)
{
	int i;
	if (NET)
		for (i = 0; i < TX; i++)
			if (!__sync_lock_test_and_set(&g_tx[i].busy, 1)) return &g_tx[i];
	return 0;
}
static void tx_send(struct tx *t, u8 const *mac, u16 type, int len)
{
	u8 irql, *b = t->buf;
	memcpy(b, mac, 6);
	memcpy(b + 6, NET_CARD, 6);
	b[12] = type >> 8;
	b[13] = type;
	t->p.data = b + 14;
	t->p.len = len < 46 ? 46 : len;
	t->p.flags = 0x800; /* the frame has its Ethernet header */
	t->p.next = 0;
	t->p.done = tx_done;
	irql = KeRaiseIrqlToDpcLevel();
	XNET_SEND(NET, 0, &t->p, 0);
	KfLowerIrql(irql);
}
void port_net_send(int type, void const *d, int n)
{
	struct tx *t;
	u8 *h;
	u32 sum = 0;
	int i;
	static u16 id;
	if (!g_peer.known || !(t = tx_get())) return;
	if (n > FRAME - 32) n = FRAME - 32;
	h = t->buf + 14;
	memset(h, 0, 28);
	h[0] = 0x45;
	i = 32 + n;
	h[2] = i >> 8;
	h[3] = i;
	id++;
	h[4] = id >> 8;
	h[5] = id;
	h[8] = 64;
	h[9] = 17;
	memcpy(h + 12, g_ip, 4);
	memcpy(h + 16, g_peer.ip, 4);
	for (i = 0; i < 20; i += 2) sum += h[i] << 8 | h[i + 1];
	sum = (sum & 0xffff) + (sum >> 16);
	sum += sum >> 16;
	sum = ~sum;
	h[10] = sum >> 8;
	h[11] = sum;
	h[20] = UDP_PORT >> 8;
	h[21] = UDP_PORT & 255;
	h[22] = g_peer.port[0];
	h[23] = g_peer.port[1];
	i = 12 + n;
	h[24] = i >> 8;
	h[25] = i;
	h[28] = 'H';
	h[29] = '1';
	h[30] = type;
	h[31] = 0;
	memcpy(h + 32, d, n);
	tx_send(t, g_peer.mac, 0x800, 32 + n);
}
/* the head: IP and UDP by hand, then "H1", the kind and a 0, then the data */
static u32 number(char **);
static int mapped(u32, u32);
/* a hanging game can still be looked into: memory (R) and the thread that is running (T), answered at once */
__attribute__((noinline)) static void inside(char *c)
{
	char op = *c++;
	u32 a, b;
	if (op == 'T')
	{
		u32 v[2];
		__asm__ volatile("movl %%fs:0x28, %0" : "=r"(v[0]));
		v[1] = tsc();
		port_net_send(8, v, 8);
		return;
	}
	a = number(&c);
	b = number(&c);
	if (b <= 1400 && mapped(a, b)) port_net_send(9, (void *)a, b);
}
/* replaces the call to CXnEnet::EnetRecv in the receive interrupt (see mkxbe.py) */
void __fastcall port_enet_recv(void *net, int edx, struct packet *p, u32 type)
{
	u8 *d = p->data;
	int n = p->len;
	void (*look)(u8 const *, int) = port_update_receive;
	if (look) look(d - 14, n + 14);
	/* the library never answers ARP; a router needs it to */
	if ((type & 0xffff) == 0x0608 && n >= 28 && d[7] == 1 && !memcmp(d + 24, g_ip, 4))
	{
		struct tx *t = tx_get();
		u8 *b;
		if (t)
		{
			b = t->buf + 14;
			memset(b, 0, 46);
			memcpy(b, d, 8);
			b[7] = 2;
			memcpy(b + 8, NET_CARD, 6);
			memcpy(b + 14, g_ip, 4);
			memcpy(b + 18, d + 8, 10);
			tx_send(t, d + 8, 0x806, 46);
		}
		return;
	}
	if ((type & 0xffff) == 8 && n >= 28 && d[0] == 0x45 && d[9] == 17 && d[22] == UDP_PORT >> 8 && d[23] == (UDP_PORT & 255) &&
		!memcmp(d + 16, g_ip, 4))
	{
		int len = (d[24] << 8 | d[25]) - 8;
		if (len < 0 || len > n - 28) return;
		memcpy(g_peer.mac, d - 8, 6);
		memcpy(g_peer.ip, d + 12, 4);
		memcpy(g_peer.port, d + 20, 2);
		g_peer.known = 1;
		if (len > 63) len = 63;
		if (d[28] == 'R' || d[28] == 'T')
		{
			char c[64];
			memcpy(c, d + 28, len);
			c[len] = 0;
			inside(c);
			return;
		}
		if (g_cmd_in - g_cmd_out < 8)
		{
			char *c = g_cmd[g_cmd_in & 7];
			memcpy(c, d + 28, len);
			c[len] = 0;
			g_cmd_in++;
		}
		return;
	}
	XNET_RECEIVE(net, 0, p, type);
}
static char g_history[3000];
static int g_hist;
void port_net_log(char const *s, int n)
{
	if (g_hist + n < sizeof g_history)
	{
		memcpy(g_history + g_hist, s, n);
		g_hist += n;
	}
	port_net_send(3, s, n);
}
static u32 number(char **p)
{
	u32 v = 0;
	char *s = *p;
	int hex = 0;
	while (*s == ' ') s++;
	if (s[0] == '0' && s[1] == 'x')
	{
		hex = 1;
		s += 2;
	}
	for (;; s++)
	{
		int c = *s, x = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
		if (x < 0) break;
		v = v * (hex ? 16 : 10) + x;
	}
	*p = s;
	return v;
}
#endif
static int mapped(u32 a, u32 n) /* a script may ask for any address: only touch memory that is there */
{
	u32 p, e = a + n - 1;
	if (!n || e < a) return 0;
	for (p = a >> 12; p <= e >> 12; p++)
	{
		u32 d = PAGE_DIRECTORY[p >> 10];
		if (!(d & 1) || (!(d & 0x80) && !(PAGE_TABLES[p] & 1))) return 0;
	}
	return 1;
}
#ifdef PORT_PLAYER
static void commands(void) {}
#else
static void commands(void)
{
	static int frozen; /* 'f 1': stand still between two pictures and only answer, to copy all memory at one moment */
	static u32 heard;
	while (g_cmd_out != g_cmd_in || frozen)
	{
		if (g_cmd_out == g_cmd_in)
		{ /* the 'f 0' may get lost on the way: 20 seconds of silence let the game go on too */
			if (GetTickCount() - heard > 20000) frozen = 0;
			continue;
		}
		heard = GetTickCount();
		char *c = g_cmd[g_cmd_out & 7], op = *c++;
		u32 a = number(&c), b = number(&c);
		if (op == 's' && a < 256)
		{
			port_opt[a] = b;
			port_log("option %u = %u", a, b);
		}
		if (op == 'l')
		{
			int i;
			for (i = 0; i < g_hist; i += 1400) port_net_send(3, g_history + i, g_hist - i > 1400 ? 1400 : g_hist - i);
		}
		if (op == 'r' && b <= 1400 && mapped(a, b)) port_net_send(2, (void *)a, b);
		if (op == 'f') frozen = a;
		if (op == 'x')
		{ /* 'x cheat_all_weapons': a line of script, run before the next step (benchmark_player.h) */
			extern char port_script[64];
			memcpy(port_script, g_cmd[g_cmd_out & 7] + 2, 62);
		}
		if (op == 'd' && b <= 1024 && mapped(a, b))
		{
			static u8 out[1032];
			*(u32 *)out = a;
			memcpy(out + 4, (void *)a, b);
			port_net_send(7, out, b + 4);
		}
		if (op == 'w' && mapped(a, 4)) *(volatile u32 *)a = b;
		g_cmd_out++;
	}
}
#endif

/* ---- the governor: when a frame would be late, shade more of it once per 2x2 pixels; go back as soon as there is time again */
int port_step, port_level, port_late, port_unsynced;
static u32 g_level_changes;
static void governor(u32 busy)
{
	/* savings that cost the processor something only when the chip is short of time: the same picture either way, so this may change at any
	   time */
	static int easy;
	if (!port_opt[O_tight_from] || busy > port_opt[O_tight_from] * 100u)
	{
		port_tight = 1;
		easy = 0;
	}
	else if (busy > port_opt[O_tight_from] * 80u)
	{
		if (easy) easy--;
	}
	else if (++easy > 12)
	{
		port_tight = 0;
		easy = 12;
	}
	port_tight_pictures += port_tight;
	/* DYNAMIC DETAIL: the same at every resolution and target. Step 0 is full detail; 1 shades the usual phases in blocks; 2 and 3 are
	   port_level 1 and 2 */
	static int calm, wait = 20, since;
	static u32 slow;
	int before = port_step, half = !port_opt[O_draw_60]; /* 30, 20 or 15 */
	if (!port_opt[O_dynamic_detail])
	{
		port_step = port_level = 0;
		port_late = port_opt[O_test_benchmark] ? 4 : 0; /* the benchmark never waits for the screen: a wait would round the times */
		return;
	}
	if (half) busy = busy * PORT_TARGET / 60; /* 33 ms or more for each picture */
	slow = slow ? (slow * 3 + busy) / 4 : busy;
	since++;
	/* too slow for the screen: show it at once instead of waiting a whole refresh more */
	port_late = half ? port_opt[O_test_benchmark] ? 4 : 0 : busy > 16200 ? 4 : port_late ? port_late - 1 : 0;
	if ((slow > 16000 && busy > 15700 || busy > 24000) && port_step < 3 && calm >= 0)
	{
		/* more detail did not last: wait longer before the next try, so that it does not flicker */
		wait = since < 90 ? wait * 2 > 160 ? 160 : wait * 2 : 20;
		port_step++;
		calm = -4; /* -4: frames already on their way were drawn the old way */
	}
	else if (slow < (port_step == 1 ? 13000u : port_step == 2 ? 14200u : 13400u))
	{
		if (++calm > wait && port_step)
		{
			port_step--;
			calm = since = 0;
		}
	}
	else if (calm > 0)
		calm = 0;
	else if (calm < 0)
		calm++;
	port_level = port_step > 1 ? port_step - 1 : 0;
	if (port_step != before) g_level_changes++;
}
void port_cold_end(void);
int port_cold_slot(int);
void port_cold_picture(void); /* cold_pages_code.h */
/* ---- large pages. The kernel maps all memory in pages of 4 KB, and the processor remembers the place of only 64 of them: 256 KB, while
   the game wanders about in 20 MB of level data. This makes a second page directory, the same as the kernel's except that every 4 MB which
   lie in memory as one plain piece are one page. The window at 0xC0000000, where the kernel and the disk driver look pages up, is entry
   0x300 of the directory and still leads to the kernel's own directory and tables, so they see (and change) what they always did. */
u32 port_large_count;
static u32 *port_large_dir, port_large_theirs, port_large_old, port_large_loads;
static int port_large_on;
volatile u32 port_large_caught;
extern long port_state_loaded;
/* but for the marks "used" and "written", which the processor sets in each directory by itself */
#define SAME_ENTRY(a, b) (!(((a) ^ (b)) & ~0x60u))
/* The kernel writes a new page table only into its own directory, in the middle of a picture too: then the first use faults. This copies
   the entry and tries again; every other fault goes to the kernel as before. (0xC0300000 shows the kernel's directory also while ours is in
   use.) */
static __attribute__((naked, used)) void port_large_fault(void)
{
	__asm__ volatile("pushl %%eax\n pushl %%ecx\n pushl %%edx\n"
					 "movl %%cr2, %%eax\n shrl $22, %%eax\n"
					 "movl 0xC0300000(,%%eax,4), %%ecx\n testb $1, %%cl\n jz 1f\n"
					 "movl %c0, %%edx\n leal (%%edx,%%eax,4), %%edx\n movl (%%edx), %%eax\n"
					 "testb $1, %%al\n jz 2f\n testb $0x80, %%al\n jnz 1f\n"
					 "2: xorl %%ecx, %%eax\n andl $0xffffff9f, %%eax\n jz 1f\n"
					 "movl %%ecx, (%%edx)\n incl %c2\n movl %%cr3, %%eax\n movl %%eax, %%cr3\n"
					 "popl %%edx\n popl %%ecx\n popl %%eax\n addl $4, %%esp\n iretl\n"
					 "1: popl %%edx\n popl %%ecx\n popl %%eax\n jmpl *%c1\n"
		:
		: "i"(&port_large_dir), "i"(&port_large_old), "i"(&port_large_caught));
}
static void large_gate(u32 to) /* entry 14 of the interrupt table: page faults */
{
	struct __attribute__((packed)) {
		unsigned short limit;
		u32 base;
	} t;
	volatile unsigned short *e;
	u32 flags;
	__asm__ volatile("sidt %0" : "=m"(t));
	e = (volatile unsigned short *)(t.base + 14 * 8);
	if (!port_large_old) port_large_old = e[0] | (u32)e[3] << 16;
	flags = interrupts_off();
	e[0] = (unsigned short)to;
	e[3] = (unsigned short)(to >> 16);
	interrupts_back(flags);
}
static void large_load(u32 cr3) /* bit 4 of cr4: pages of 4 MB allowed */
{
	__asm__ volatile("pushfl; cli; movl %%cr4, %%eax; orl $0x10, %%eax; movl %%eax, %%cr4; wbinvd; movl %0, %%cr3; popfl"
		:
		: "r"(cr3)
		: "eax", "memory");
}
static int large_plain(int i) /* 4 MB in one piece, cached, readable and writable? */
{
	int k;
	if (!(PAGE_DIRECTORY[i] & 1) || PAGE_DIRECTORY[i] & 0x80 || port_cold_slot(i - 0x200)) return 0;
	for (k = 0; k < 1024; k++)
		if ((PAGE_TABLES[i * 1024 + k] & 0xffffff9f) != (((i - 0x200) * 1024 + k) << 12 | 3)) return 0;
	return 1;
}
#include "port/disk/checkpoint.h"
#include "port/test/level_data_probe.h"
#include "port/system/large_pages_guard.h"
void port_large_pause(void) /* off until the next picture */
{
	port_stall_end_all();
	if (!port_large_on) return;
	large_load(port_large_theirs);
	large_gate(port_large_old);
	port_large_on = port_large_resting = 0;
	port_log("large pages: off, %u entries caught", port_large_caught);
}
void port_lent_sound_end(void);
void port_copy_end(void), port_copy_seen(unsigned long); /* early_copy.h */
void port_large_off(void) /* before the game starts another program */
{
	port_copy_end();
	port_large_pause();
	port_cold_end();
	port_lent_sound_end();
}
static int used_count = -1;
static void large_pages(void)
{
	int i, changed = 0;
	u32 cr3, f, *mine = port_large_dir;
	if (port_large_resting && port_opt[O_large_pages]) /* a kernel call that moves page tables came: large_pages_guard.h */
	{
		if (large_begin(port_stall_busy))
		{
			used_count = -1;
			port_large_loads = port_state_loaded;
		}
		return;
	}
	if (port_large_on)
	{
		/* scene_savings: both directories are 8 KB, 256 lines of the cache, and hardly anything in them is in use. An entry that is in use
		   here is compared in every picture, as ever; that a new one has come is noticed at its first use (port_large_fault), or here
		   within 8 pictures */
		static unsigned short used[160];
		static int turn;
		static u32 caught;
		int k, n = 1024;
		int look = port_large_loads != (u32)port_state_loaded;
		port_large_loads = port_state_loaded;
		if (SCENE(8) && !look)
		{
			if (used_count < 0 || caught != port_large_caught)
			{
				caught = port_large_caught;
				for (used_count = i = 0; i < 1024; i++)
					if (mine[i])
					{
						if (used_count == 160)
						{
							used_count = -1;
							break;
						}
						used[used_count++] = i;
					}
			}
			if (used_count >= 0)
			{
				turn = (turn + 128) & 1023;
				n = used_count + 128;
			}
		}
		for (k = 0; k < n; k++)
		{
			u32 e;
			i = n == 1024 ? k : k < used_count ? used[k] : turn + k - used_count;
			e = PAGE_DIRECTORY[i];
			if (mine[i] & 0x80 && i >= 0x200 && i < 0x210 && !(e & 0x80))
			{
				if ((look || !(e & 1)) && !large_plain(i))
				{
					mine[i] = e;
					changed = 1;
					port_large_count--;
				}
			}
			else if (!SAME_ENTRY(mine[i], e))
			{
				mine[i] = e;
				changed = 1;
			}
		}
		if (changed || !SCENE(8)) used_count = -1; /* look again which are in use */
		/* another thread may load the kernel's directory */
		if (changed)
		{
			f = interrupts_off();
			__asm__ volatile("movl %%cr3, %0" : "=r"(cr3));
			large_load(cr3);
			interrupts_back(f);
		}
	}
	if (!port_opt[O_large_pages] == !port_large_on) return;
	port_stall_finish();
	if (port_large_on)
	{
		port_large_pause();
		return;
	}
	if (!mine && !(mine = port_large_dir = MmAllocateContiguousMemoryEx(4096, 0, 0xffffffff, 0, 4)))
	{
		port_opt[O_large_pages] = 0;
		port_log("!no memory for a page directory");
		return;
	}
	guard_start();
	if (!large_begin(0)) return;
	used_count = -1;
	port_large_loads = port_state_loaded;
	port_log("large pages: %d", port_large_count);
}
/* ---- where the CPU is: a thread above the game's looks every ms at what it interrupted */
static u32 (*g_sampled)[16];
static volatile u32 g_sample_in;
static u32 g_sample_out;
static u8 *g_game_thread;
static u32 EXP sampler(void *unused)
{
	for (;;)
	{
		XAPI_SLEEP(port_opt[O_test_profiler] ? 1 : 100);
		if (port_opt[O_test_profiler])
		{
			u32 *p = *(u32 **)(g_game_thread + 0x24), *end = *(u32 **)(g_game_thread + 0x1c), *s = g_sampled[g_sample_in & 255];
			int i, n;
			memset(s, 0, 64);
			s[15] = g_phase + 1;
			for (i = 2; i < 200 && p + i + 2 < end; i++)
				if (p[i + 1] == 8 && (p[i + 2] & 0xffc08202) == 0x202 && ((p[i] >= 0x11000 && p[i] < 0x800000) || p[i] >= 0x80010000))
				{
					u32 *f = (u32 *)p[i - 2];
					s[0] = p[i]; /* trap frame: ..., ebp, error code, eip, cs, flags */
					for (n = 1; n < 15 && f > p + i && f + 1 < end && !((u32)f & 3); n++)
					{
						s[n] = f[1];
						if ((u32 *)f[0] <= f) break;
						f = (u32 *)f[0];
					}
					break;
				}
			if (!s[0]) /* the thread waits: no trap frame, but its kernel stack holds the way there */
				for (n = i = 0; n < 15 && i < 400 && p + i < end; i++)
					if ((p[i] >= 0x11000 && p[i] < 0x800000) || p[i] >= 0x80010000 && p[i] < 0x80060000) s[n++] = p[i] | (n ? 0 : 0x40000000);
			g_sample_in++;
		}
	}
}
static void samples(void)
{
	static int started;
	if (!port_opt[O_test_profiler])
	{
		g_sample_out = g_sample_in;
		return;
	}
	if (!started)
	{
		void *h;
		if (!(g_sampled = port_tool_memory(256 * 64)))
		{
			port_opt[O_test_profiler] = 0;
			port_log("!no memory for samples");
			return;
		}
		started = 1;
		__asm__("movl %%fs:0x28, %0" : "=r"(g_game_thread));
		h = XAPI_CREATE_THREAD(0, 8192, sampler, 0, 0, 0);
		if (h)
			XAPI_SET_THREAD_PRIORITY(h, 15);
		else
			port_log("!no sampler thread");
	}
	while (g_sample_out != g_sample_in)
	{
		u32 n = g_sample_in - g_sample_out, at = g_sample_out & 255;
		if (n > 256)
		{
			g_sample_out = g_sample_in;
			break;
		}
		if (n > 21) n = 21;
		if (n > 256 - at) n = 256 - at;
		port_net_send(5, g_sampled[at], n * 64);
		g_sample_out += n;
	}
}
/* ---- graphics chip clock, an idea from grimdoomer's Halo-2-HD (own code): O_gpu_clock = multiplier, 16.667 MHz * n / 2; 28 is stock
   (233 MHz), 32 (266 MHz) his default for most consoles and the most allowed here. Lasts until the power is cycled. Heat can kill the chip
   and it has no sensor: the fan goes up first, and too warm a processor or board puts the clock back. */
enum { CLOCK_STOCK = 28, CLOCK_MOST = 32, CPU_HOT = 68, BOARD_HOT = 58 };
u32 port_heat[6]; /* processor and board in degrees C, fan in 1/50, clock register, readings, times put back */
extern void EXP port_BlockUntilIdle(void) __asm__("?KickOffAndWaitForIdle@D3D@@YGXXZ");
__declspec(dllimport) long EXP HalReadSMBusValue(u8, u8, u8, u32 *);
__declspec(dllimport) long EXP HalWriteSMBusValue(u8, u8, u8, u32);
/* the chip's timer runs on this clock too: faster by the same ratio */
#define CHIP_CLOCK (CHIP_REGISTER(CHIP_CLOCK_REGISTER) >> 8 & 255)
#define CHIP_US_AT(ns, clock) ((ns) / 1000 * CLOCK_STOCK / (clock))
/* the small controller that looks after power, fan and temperatures */
enum {
	SMC = 0x20,
	SMC_FAN_BY_HAND = 5,
	SMC_FAN = 6, /* in 1/50 */
	SMC_PROCESSOR_HEAT = 9,
	SMC_BOARD_HEAT = 10,
	SMC_FAN_NOW = 16
};
static u32 smc(u8 reg)
{
	u32 v = 0;
	return HalReadSMBusValue(SMC, reg, 0, &v) < 0 ? 0 : v & 255;
}
static int smc_set(u8 reg, u32 v) { return HalWriteSMBusValue(SMC, reg, 0, v) >= 0; }
static int g_fan; /* percent; 0: the console looks after it */
static void gpu_clock(void)
{
	volatile u32 *pll = &CHIP_REGISTER(CHIP_CLOCK_REGISTER);
	static int too_hot, missed;
	static u32 frames;
	int want = port_opt[O_gpu_clock], now = *pll >> 8 & 255, f = port_opt[O_fan_speed];
	u32 t;
#ifdef PORT_PLAYER
	if (want <= CLOCK_STOCK && f == 75) f = 0; /* at the original speed the console looks after its own fan */
#endif
	if (want && (want < CLOCK_STOCK || too_hot)) want = CLOCK_STOCK; /* once too warm: until the next start, whatever the settings say */
	if (too_hot) f = 100;
	if (want > CLOCK_MOST) want = CLOCK_MOST;
	if (want > CLOCK_STOCK && f < 75) f = 75;
	if (f > 100) f = 100;
	if (f != g_fan)
	{
		if (f && !smc_set(SMC_FAN, f / 2)) return; /* no fan, no faster clock */
		XAPI_SLEEP(100); /* the controller needs a moment between the two */
		if (!smc_set(SMC_FAN_BY_HAND, f != 0)) return;
		g_fan = f;
	}
	if (want && want != now)
	{
		t = tsc();
		port_BlockUntilIdle();
		port_stall_note(STALL_CHIP_IDLE, t, 0);
		now += want > now ? 1 : -1;
		*pll = (*pll & ~0xff00u) | (u32)now << 8;
		for (t = tsc(); tsc() - t < 2000 * MHZ;); /* 2 ms for the clock to settle */
	}
	if ((want || f) && !(frames++ & 63))
	{
		port_heat[0] = smc(SMC_PROCESSOR_HEAT);
		port_heat[1] = smc(SMC_BOARD_HEAT);
		port_heat[2] = smc(SMC_FAN_NOW);
		port_heat[3] = *pll;
		port_heat[4]++;
		missed = port_heat[0] && port_heat[1] ? 0 : missed + 1; /* three times no answer counts as too warm */
		if (want > CLOCK_STOCK && (missed > 2 || port_heat[0] >= CPU_HOT || port_heat[1] >= BOARD_HOT))
		{
			too_hot = 1;
			port_opt[O_gpu_clock] = CLOCK_STOCK;
			port_opt[O_fan_speed] = 100;
			port_heat[5]++;
		}
	}
}
/* back to the original speed, before another program starts: Direct3D sets the chip's timer by the clock it finds. The fan goes back to the
   console. crashed: the chip may never come to rest */
static void clock_stock(int crashed)
{
	volatile u32 *pll = &CHIP_REGISTER(CHIP_CLOCK_REGISTER);
	u32 t;
	port_opt[O_gpu_clock] = CLOCK_STOCK;
	while ((*pll >> 8 & 255) > CLOCK_STOCK)
	{
		if (!crashed) port_BlockUntilIdle();
		*pll = (*pll & ~0xff00u) | ((*pll >> 8 & 255) - 1) << 8;
		for (t = tsc(); tsc() - t < 2000 * MHZ;);
	}
	if (g_fan && smc_set(SMC_FAN_BY_HAND, 0)) g_fan = 0;
}
void port_clock_stock(void) { clock_stock(0); }
void port_clock_crashed(void) { clock_stock(1); }
/* ---- end of a frame: read the stamps of the oldest slot */
static struct sample {
	u32 tick, us, free_kb;
	u16 stamps, spare;
	u16 cpu[NUMBER_OF_PORT_PHASES], gpu[NUMBER_OF_PORT_PHASES];
} g_batch[8];
static int g_nbatch;
unsigned long EXP GetTickCount(void);
extern int port_model_count, port_models_last;
/* the benchmark's own record, a row per picture from the start of the level: port_state_sum shows whether two runs are the same */
enum { BENCH = 5400 };
struct port_bench_row {
	u32 seed;
	u16 time, cpu, gpu, tick;
} *port_bench; /* 64 KB, there once the benchmark runs: the tools read the address first */
int port_bench_rows = BENCH;
u32 port_state_sum(void);
long game_time_get(void);
/* O_test_benchmark: the one switch for a run that is the same every time. Same step per picture, same player, same random numbers, same
   picture settings */
__attribute__((used)) struct {
	char mark[8];
	volatile long on;
} port_direct = { "PORTDIR", 0 }; /* a tool can find the mark in the file and turn this on before the start */
/* O_test_saved_state: 1 keeps the exact state of the game at step port_core_step (d:\\core\\battle.bin), 2 goes back to it: the benchmark
   can start in the battle */
int port_core_step = 900, port_run;
extern void main_save_core_name(char const *), main_load_core_name(char const *);
static void core(void)
{
	if (port_opt[O_test_saved_state] == 1 && game_time_get() >= port_core_step)
	{
		port_opt[O_test_saved_state] = 0;
		main_save_core_name("battle.bin");
	}
	if (port_opt[O_test_saved_state] == 2)
	{
		port_opt[O_test_saved_state] = 0;
		main_load_core_name("battle.bin");
		port_run++;
		port_bench_rows = 0;
	}
}
/* the empty asm keeps the compiler from working out that the vector is unset, which would let it use the zeros in play too */
__attribute__((noinline)) void port_unset_vector(float *v)
{
	if (port_opt[O_test_benchmark]) v[0] = v[1] = v[2] = 0.f;
	__asm__ volatile("" : : "r"(v) : "memory");
}
static void bench_mode(void)
{
	static int on;
	int b = port_opt[O_test_benchmark] != 0;
	if (b == on) return;
	on = b;
	port_opt[O_test_fixed_step] = b ? 2 : 0;
	port_opt[O_test_player] = b;
	port_opt[O_dynamic_detail] = !b && port_auto();
	if (b)
	{
		port_opt[O_gpu_clock] = 32;
		port_opt[O_fan_speed] = 75;
	}
}
static void bench(u32 us, u32 cpu, u32 gpu)
{
#ifndef PORT_PLAYER
	static long last;
	long now = game_time_get();
	if (!port_opt[O_test_fixed_step]) return;
	if (now < last && now < 5) port_bench_rows = 0;
	last = now;
	if (!port_bench && !(port_bench = port_tool_memory(BENCH * sizeof *port_bench))) return;
	if (port_bench_rows < BENCH)
	{
		int i = port_bench_rows++;
		port_bench[i].seed = i && port_bench[i - 1].tick == now ? port_bench[i - 1].seed : port_state_sum();
		port_bench[i].time = us / 10 > 65535 ? 65535 : us / 10;
		port_bench[i].cpu = cpu / 10;
		port_bench[i].gpu = gpu / 10;
		port_bench[i].tick = now;
	}
#endif
}
#include "port/chip/refused_commands.h"
int port_pictures;
static u32 checkpoint_frame_done;
extern int port_two_corners; /* with two buffers for corners the chip must have left the picture before the last */
void port_frame_end(void)
{
	u32 p6 = tsc();
	port_refused_on();
	port_cold_picture();
	port_pictures++;
	{
		static u32 before;
		u32 us = (p6 - before) / MHZ;
		before = p6;
		if (port_picture_pace.reset) memset(&port_picture_pace, 0, sizeof port_picture_pace);
		port_picture_pace.pictures++;
		port_picture_pace.over[0] += us > 20000;
		port_picture_pace.over[1] += us > 40000;
		port_picture_pace.over[2] += us > 100000;
		if (us > port_picture_pace.worst) port_picture_pace.worst = us;
	}
	if (g_phase == P_overlay) port_stall_note(STALL_PRESENT, g_last, 0);
	phase_only(P_present); /* waiting for the chip is not work */
	if (D3D_DEVICE && *D3D_DEVICE)
	{ /* the processor may be one picture ahead of the graphics chip, not more: further ahead it only stalls for longer later, and the
		 controls lag */
		static u32 mark[4];
		extern int port_loading_now;
		int lead = port_two_corners ? 1 : port_opt[O_gpu_lead];
		port_loading_now = 0;
		u32 t = D3D_SET_FENCE(0);
		if (lead > 0 && lead < 4) D3D_BLOCK_ON_TIME(mark[(port_pictures - lead) & 3], 0);
		port_stall_note(STALL_CHIP_LEAD, p6, 0);
		mark[port_pictures & 3] = t;
	}
	phase_only(P_overlay);
	struct slot *s = &g_slot[g_cur];
	u32 now = tsc();
	int i;
	static u32 frames;
	s->us = (now - g_frame_start) / MHZ;
	g_frame_start = now;
	s->tick = GetTickCount();
	if (!(frames++ & 63))
	{
		u32 m[9] = { sizeof m };
		MmQueryStatistics(m);
		g_free_kb = m[2] * 4;
	}
	wait_log_picture(s->us, s->cpu);
	if (s->us > 25000 && port_opt[O_stall_log])
	{
		int w = 0;
		u32 most;
		for (i = 1; i < NUMBER_OF_PORT_PHASES; i++)
			if (s->cpu[i] > s->cpu[w]) w = i;
		most = s->cpu[w] / MHZ;
		port_stall_note(STALL_PICTURE, now - s->us * MHZ, w << 24 | (most > 0xffffff ? 0xffffff : most));
	}
	if (s->us > 40000)
	{
		int w = 0;
		for (i = 1; i < NUMBER_OF_PORT_PHASES; i++)
			if (s->cpu[i] > s->cpu[w]) w = i;
		{ /* never to the disk: that makes the next frame slow */
			char b[80];
			int n = snprintf(
				b, sizeof b, "slow frame: %u ms, %u of them in phase %d, tick %u\n", s->us / 1000, s->cpu[w] / MHZ / 1000, w, s->tick);
			port_net_send(3, b, n);
		}
	}
	phase_only(P_present); /* and neither is measuring: the chip's reports, the benchmark's sum of the game's state */
	g_cur = (g_cur + 1) % SLOTS;
	s = &g_slot[g_cur];
	if (s->us)
	{
		struct sample *o = &g_batch[g_nbatch];
		struct report *r = g_reports ? &g_reports[g_cur * STAMPS] : 0;
		u32 cpu = 0, gpu = 0, v;
		if (g_few)
		{
			if (r && s->n > 1 && r[s->n - 1].status != 0xffffffff)
			{
				u32 clock = CHIP_CLOCK, at = r[0].lo;
				for (i = 0; i + 1 < s->n; i++)
				{
					u32 next = r[i + 1].lo;
					if (s->id[i] == P_scale) port_copy_seen(CHIP_US_AT(next - at, clock));
					if (s->id[i] != P_wait && s->id[i] != P_overlay)
					{
						v = CHIP_US_AT(next - at, clock);
						gpu += v > 60000 ? 60000 : v;
					}
					at = next;
				}
				governor(gpu);
			}
		}
		else
		{
			memset(o, 0, sizeof *o);
			o->tick = s->tick;
			o->us = s->us;
			o->free_kb = g_free_kb;
			for (i = 0; i < NUMBER_OF_PORT_PHASES; i++)
			{
				v = s->cpu[i] / MHZ;
				o->cpu[i] = v > 65535 ? 65535 : v;
				if (i != P_wait && i != P_present && i != P_loop) cpu += v;
			}
			if (r && s->n > 1 && r[s->n - 1].status != 0xffffffff)
			{
				u32 clock = CHIP_CLOCK, at = r[0].lo; /* neither the reports nor the register are in the cache: read each once */
				{
					static u32 first;
					o->spare = CHIP_US_AT(at - first, clock);
					first = at;
				}
				o->stamps = s->n;
				for (i = 0; i + 1 < s->n; i++)
				{
					u32 next = r[i + 1].lo;
					v = CHIP_US_AT(next - at, clock);
					at = next;
					if (s->id[i] == P_scale) port_copy_seen(v);
					o->gpu[s->id[i]] += v > 60000 ? 60000 : v;
					if (s->id[i] != P_wait && s->id[i] != P_present && s->id[i] != P_loop && s->id[i] != P_overlay) gpu += v;
				}
				governor(gpu);
			}
		}
		bench(s->us, cpu, gpu);
		g_sum.frames++;
		g_sum.us += s->us;
		g_sum.cpu_us += cpu;
		g_sum.gpu_us += gpu;
		if (s->us > g_sum.worst) g_sum.worst = s->us;
		if (g_sum.us > 500000)
		{
			u32 f = g_sum.frames;
			g_shown.fps10 = f * 10000000u / g_sum.us;
			g_shown.ms10 = g_sum.us / f / 100;
			g_shown.cpu10 = g_sum.cpu_us / f / 100;
			g_shown.gpu10 = g_sum.gpu_us / f / 100;
			g_shown.worst = g_sum.worst / 100;
			memset(&g_sum, 0, sizeof g_sum);
		}
		if (!g_few && ++g_nbatch == 8)
		{
			port_net_send(1, g_batch, sizeof g_batch);
			g_nbatch = 0;
		}
	}
	memset(s, 0, sizeof *s);
	phase_only(P_overlay);
	g_few = !PORT_LISTENED && port_opt[O_frame_counter] < 2 && !port_opt[O_test_fixed_step] && !port_opt[O_test_benchmark] &&
		!port_opt[O_test_cpu_events] && !port_opt[O_test_profiler];
	port_models_last = port_model_count;
	port_model_count = 0;
	commands();
	port_probe_picture();
	port_xdk_forget();
#ifndef PORT_PLAYER
	samples();
	bench_mode();
	core();
#endif
	large_pages();
	gpu_clock();
	if (checkpoint_loaned && !port_stall_busy) port_stall_finish(); /* gives the textures their memory back */
	checkpoint_frame_done = tsc();
}
static void port_stall_between(void)
{
	if (checkpoint_frame_done) port_stall_note(STALL_BETWEEN, checkpoint_frame_done, 0);
	checkpoint_frame_done = 0;
}
int port_overlay_fps(void) { return (g_shown.fps10 + 5) / 10; }
int port_overlay_line(int line, char *b, int n)
{
#define T(x) (x) / 10, (x) % 10
	if (port_opt[O_frame_counter] < 1) return 0;
	if (line == 0)
	{
		snprintf(b, n, "%d", (g_shown.fps10 + 5) / 10);
		return 1;
	}
	if (port_opt[O_frame_counter] < 2) return 0;
	if (line == 1)
	{
		snprintf(b, n, "frame %d.%d ms  slowest %d.%d", T(g_shown.ms10), T(g_shown.worst));
		return 1;
	}
	if (line == 2)
	{
		snprintf(b, n, "cpu %d.%d ms  gpu %d.%d ms  level %d (%u)  %u KB free", T(g_shown.cpu10), T(g_shown.gpu10), port_step,
			g_level_changes, g_free_kb);
		return 1;
	}
	return 0;
}

/* ---- the models of a picture: a tool reads the list and has them drawn one at a time (O_test_models = 2 + which) */
struct {
	char name[40];
	int lod, flags, parts, triangles[4], vertices[4];
} port_models[96];
int port_model_count, port_models_last;
static int g_model;
int port_model_begin(char const *name, float pixels, int flags)
{
	int n = 0, i;
	if (port_model_count >= 96)
	{
		g_model = 95;
		return 1;
	}
	g_model = port_model_count++;
	memset(&port_models[g_model], 0, sizeof port_models[0]);
	while (name && name[n]) n++;
	n = n > 39 ? n - 39 : 0;
	for (i = 0; name && name[n + i]; i++) port_models[g_model].name[i] = name[n + i];
	port_models[g_model].lod = pixels;
	port_models[g_model].flags = flags;
	return port_opt[O_test_models] == 1 || port_opt[O_test_models] - 2 == g_model;
}
__attribute__((used)) int port_mix[24][2];
void port_model_part(int kind, int triangles, int vertices)
{
	port_models[g_model].parts++;
	port_models[g_model].triangles[kind & 3] += triangles;
	port_models[g_model].vertices[kind & 3] += vertices;
}
