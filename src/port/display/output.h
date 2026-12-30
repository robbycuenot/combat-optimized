#include "port/system/library.h"
#include "port/system/processor.h"
#ifndef PORT_OFFCHECK
#define PORT_OFFCHECK 0 /* 1 in the offline check: the frozen game still had the fog trim at 480 lines */
#endif
/* 1280x720 output. The game keeps drawing its 640x480 (anamorphic) frame into a buffer of our own;
   when a frame is shown it is scaled up into Direct3D's 1280x720 back buffer. Included by rasterizer_xbox.c.
   480p has no way of telling a TV that the picture is 16:9 (Direct3D's widescreen flag selects the same signal), 720p always is. */
struct port_tile {
	unsigned long flags;
	void *memory;
	unsigned long size, pitch, ztag, zoffset;
};
void __stdcall port_SetTile(unsigned long, struct port_tile *) __asm__("_D3DDevice_SetTile@8");
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(
	unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
IDirect3DSurface8 port_color, port_depth;

/* ask for 720p when the console offers it (component/HD cable and 720p enabled in the console's settings) */
int port_narrow, port_color16, port_one_screen;
int port_second_screen; /* O_second_screen_1080 in effect: second_screen.h */
unsigned long port_spare_screen, port_spare_screen_size;
static int port_narrow_side;
int port_queue; /* 1: three screen buffers, so a quick picture's spare time covers a slow one after it */
static void port_choose_mode(D3DPRESENT_PARAMETERS *p)
{
	unsigned long caps = D3D_DISPLAY_CAPABILITIES();
	port_hd = 0;
	{ void port_update_first(void); port_update_first(); }
	port_settings_load();
	port_running[0] = port_set[S_size];
	port_running[1] = port_set[S_shape];
	port_screen_w = 1280;
	port_out_h = 720;
	port_wide = port_set[S_shape] ? 1.f : 4.f / 3.f;
	port_side = 0;
	if (port_set[S_shape] == 2 && (port_set[S_size] == 0 || port_set[S_size] == 2) &&
		port_mode_wide(caps, port_set[S_size] ? 720 : 960, port_set[S_size] ? 540 : 720))
	{
		port_screen_w = port_set[S_size] ? 720 : 960;
		port_out_h = port_set[S_size] ? 540 : 720;
	}
	else if (port_set[S_size] == 2 && port_mode_wide(caps, 960, 540))
	{
		port_screen_w = 960;
		port_out_h = 540;
	}
	else if (port_set[S_size] == 3 && (caps & CAPABILITY_CABLE) == CAPABILITY_HD_CABLE && caps & CAPABILITY_1080)
	{
		port_screen_w = 1920;
		port_out_h = 1080;
		port_refresh = 30;
	}
	else if (port_set[S_size] == 1)
	{
		port_screen_w = port_set[S_shape] != 2 && port_mode_wide(caps, 854, 480) ? 854 : 640;
		port_out_h = 480;
		if (port_screen_w == 854 && !port_set[S_shape])
			port_wide =
				854 / 640.f; /* 4/3 would be 853.33 dots: letters a third of a dot off, with the edge of their neighbour on the sheet */
	}
	port_one_screen = port_out_h == 1080 && port_opt[O_one_screen_1080];
	port_narrow = port_one_screen ? port_set[S_shape] ? 1440 : 1920 : port_out_h == 1080 && port_opt[O_narrow_1080] >= 960 && port_opt[O_narrow_1080] < 1920
		? (port_set[S_shape] ? port_opt[O_narrow_1080] * 3 / 4 : port_opt[O_narrow_1080]) & ~31
		: 0;
	port_color16 = port_out_h == 1080 && port_opt[O_narrow_1080] == 16; /* for tests: 1920 dots in 16 bits */
	if (port_one_screen) port_opt[O_corner_lists] = 0; /* they save the processor work, which here always waits for the chip: 512 KB for textures instead */
	port_narrow_side = port_set[S_shape] ? 240 : 0; /* 4:3: 1440 dots in the middle, black beside them */
	port_out_w = port_narrow ? port_narrow : port_screen_w;
	if (!port_narrow && port_set[S_shape] && port_out_h >= 480 && port_screen_w * 3 > port_out_h * 4)
	{
		port_out_w = port_out_h * 4 / 3;
		port_side = PORT_1080 ? (port_screen_w - port_out_w) / 2 + 32 & ~63 : (port_screen_w - port_out_w) / 2 + 16 & ~31;
	}
#ifdef WIDE
	port_hd = (caps & CAPABILITY_CABLE) == CAPABILITY_HD_CABLE &&
		(caps &
			(PORT_OUT_H == 1080         ? CAPABILITY_1080
					: PORT_OUT_H <= 540 ? CAPABILITY_480
										: CAPABILITY_720));
	if (!port_hd) /* the size chosen cannot be sent: 480 progressive lines if those can, else the original output */
	{
		port_screen_w = port_out_w = 640;
		port_out_h = 480;
		port_side = port_narrow = port_color16 = port_one_screen = 0;
		port_hd = (caps & CAPABILITY_CABLE) == CAPABILITY_HD_CABLE && caps & CAPABILITY_480;
	}
#endif
	if (port_hd)
	{
		if (port_screen_w == 640 || port_screen_w == 1280) port_mode_shape(caps, port_screen_w, port_out_h);
		p->BackBufferWidth = PORT_SCREEN_W;
		p->BackBufferHeight = PORT_OUT_H == 540 ? PORT_BUFFER_H : PORT_OUT_H;
		port_queue = PORT_OUT_H <= 540;
		p->BackBufferCount = 1 + port_queue;
		p->Flags |= 0x40;
		p->Flags = port_wide > 1.f || port_screen_w != 640 ? p->Flags | 0x10 : p->Flags & ~0x10ul; /* widescreen, progressive */
		p->EnableAutoDepthStencil = FALSE;
		if (PORT_1080) p->Flags = (p->Flags & ~0x40ul) | 0x20; /* interlaced: the only 1080-line mode Direct3D knows */
		if (PORT_1080 && !PORT_TRUE1080) p->BackBufferFormat = D3DFMT_LIN_R5G6B5;
		if (PORT_TRUE1080)
		{ /* Direct3D's list of line lengths for tiles goes 7168, 10240: for 1920 dots of 32 bits that wastes 2 KB a line, 4.2 MB in all.
			 The chip can do 8192 (the depth buffer has it) */
			unsigned long volatile *e = (unsigned long volatile *)D3D_TILE_PITCHES;
			unsigned long flags;
			if (e[-1] == 0x1c00 && e[0] == 0x2800)
			{
				unsigned long cr0 = write_protection_off(&flags);
				e[0] = 0x2000;
				write_protection_back(cr0, flags);
			}
			else if (e[0] != 0x2000)
				port_log("1080: another list of line lengths, %08X %08X", e[-1], e[0]);
		}
#ifndef PORT_UPSCALE
		port_native = 1;
		port_sx = PORT_OUT_W / 640.f;
		port_sy = PORT_OUT_H / 480.f;
#endif
		port_texture_pages = port_native ? PORT_NATIVE_TEXTURE_PAGES : PORT_HD_TEXTURE_PAGES;
	}
	port_log("video: console offers %08X, using %s", caps, port_native ? "native" : port_hd ? "1280x720, drawn at 640x480" : "640x480");
}

#define PORT_PRIMARY_SIZE \
	(port_native ? (PORT_OUT_W - 1) | (PORT_OUT_H - 1) << D3DSIZE_HEIGHT_SHIFT | (PORT_COLOR_PITCH / 64 - 1) << D3DSIZE_PITCH_SHIFT \
				 : RASTERIZER_TARGET_RENDER_PRIMARY_SIZE)
#define PORT_PRIMARY_FORMAT \
	(PORT_COLOR16 && port_native ? ((RASTERIZER_TARGET_RENDER_PRIMARY_FORMAT & ~0xff00ul) | D3DFMT_LIN_R5G6B5 << 8) \
								 : RASTERIZER_TARGET_RENDER_PRIMARY_FORMAT)
#define PORT_DEPTH_SIZE \
	(port_native ? (PORT_OUT_W - 1) | (PORT_OUT_H - 1) << D3DSIZE_HEIGHT_SHIFT | (PORT_DEPTH_PITCH / 64 - 1) << D3DSIZE_PITCH_SHIFT \
				 : RASTERIZER_TARGET_RENDER_PRIMARY_SIZE)
/* experiment: switch off texture stages (O_test_no_textures, one bit per stage) */
static unsigned long port_stage_mask(void)
{
	unsigned long m = ~0ul;
	int i;
	for (i = 0; i < 4; i++)
		if (port_opt[O_test_no_textures] >> i & 1) m &= ~(31ul << 5 * i);
	return m;
}
/* Coarse shading. The 1280x720 buffers are drawn as 640x360 buffers with 4 samples per pixel: the pixel shader and its textures run once
   per 2x2 block, while depth, stencil and blending still work on every real pixel, so edges and masks keep the full resolution. */
int port_block;
extern int port_band_on;
void port_band_again(void); /* light_rectangle.h */
/* the bit of O_block_phases that belongs to a phase; 0: never in blocks */
static unsigned long const port_block_bits[NUMBER_OF_PORT_PHASES] = { [P_reflections] = 1 << 0,
	[P_diffuse_textures] = 1 << 1,
	[P_lightmaps] = 1 << 2,
	[P_glass] = 1 << 3,
	[P_fog] = 1 << 4,
	[P_particles] = 1 << 5,
	[P_transparent] = 1 << 6,
	[P_decals] = 1 << 7,
	[P_decals2] = 1 << 8,
	[P_specular_lightmaps] = 1 << 9,
	[P_lights_diffuse] = 1 << 10,
	[P_lights_specular] = 1 << 11,
	[P_fog_screen] = 1 << 12,
	[P_shadows] = 1 << 13,
	[P_detail_objects] = 1 << 14,
	[P_sky] = 1 << 15,
	[P_reflection_masks] = 1 << 16,
	[P_objects] = 1 << 17 };
/* Direct3D changes the surface without waiting for the pixels of the last one. Once in about a hundred battles the chip then drew with the
   line length of the small shadow picture beside the big one's address, reported a write past the end of memory and stopped (Direct3D's
   answer to that is int 3). Its line length and place, sent a second time now that the format is known, stop that: 19000 pictures with 100
   times the shadow switches, where it stopped after 5000 without. Waiting before the switch did not help */
void port_surface_again(void)
{
	unsigned long *d = D3D_DEVICE, *p;
	IDirect3DSurface8 *c = *(IDirect3DSurface8 **)((char *)d + D3D_RENDER_TARGET),
					  *z = *(IDirect3DSurface8 **)((char *)d + D3D_DEPTH_TARGET);
	unsigned long a = D3D_GET_PITCH(c), b = z ? D3D_GET_PITCH(z) : a;
	p = D3D_START_PUSH(d);
	*p++ = CHIP_COMMAND(CHIP_SURFACE_PITCH, 3);
	*p++ = a | b << 16;
	*p++ = c->Data;
	*p++ = z ? z->Data : 0;
	*d = (unsigned long)p;
	port_xdk_forget(); /* after a change of surface everything goes out again, as without known_state: the constants and the viewport also
	                      make the chip finish what it has */
}
static void port_block_set(int on)
{
	unsigned long *d = D3D_DEVICE, *p;
	D3DVIEWPORT8 v = { 0, 0, PORT_OUT_W, PORT_OUT_H, 0.f, PORT_FAR };

	/* Direct3D works out the viewport again whenever the kind of vertex shader changes, so it has to know: its own multisample type and
	   scale */
	D3D_MULTISAMPLE_TYPE = on ? 0x1122 : 0x0011; /* 2 x 2 samples */
	D3D_MULTISAMPLE_ANTIALIAS = 1;
	((float *)d)[D3D_SAMPLE_SCALE / 4] = ((float *)d)[D3D_SAMPLE_SCALE / 4 + 1] = on ? .5f : 1.f; /* pixels per sample */
	if (on && port_opt[O_block_depth_bias] >= 2 && port_opt[O_block_depth_bias] < 32)
		v.MinZ = -(float)(1 << (port_opt[O_block_depth_bias] - 2)) / 16777215.f; /* a hair nearer, so that the same surface passes */
	p = D3D_START_PUSH(d);
	*p++ = CHIP_COMMAND(CHIP_WAIT_FOR_IDLE, 1);
	*p++ = 0; /* wait for idle */
	*p++ = CHIP_COMMAND(CHIP_CLIP_HORIZONTAL, 2);
	*p++ = (unsigned long)(PORT_OUT_W >> on) << 16;
	*p++ = (unsigned long)(PORT_OUT_H >> on) << 16;
	*p++ = CHIP_COMMAND(CHIP_SURFACE_FORMAT, 1);
	*p++ = (on ? 0x2128 : 0x0128) - (PORT_COLOR16 ? 5 : 0); /* A8R8G8B8 (or R5G6B5), Z24S8, linear; 4 samples */
	*p++ = CHIP_COMMAND(CHIP_ANTIALIASING, 1);
	*p++ = 0xffff0001;
	*d = (unsigned long)p;
	IDirect3DDevice8_SetViewport(global_d3d_device, &v);
	port_block = on;
	port_band_again();
}
static int port_in_holes;
void port_block_end(void)
{
	port_in_holes = 0;
	if (port_block) port_block_set(0);
}
void port_holes(int on) /* only in passes over the level, which all want EQUAL and no bias */
{
	if (on == port_in_holes || (on && (!port_block || !(port_opt[O_block_corrections] & 1)))) return;
	port_block_set(!on);
	port_in_holes = on;
	SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_EQUAL);
	SetRenderStateSmart(D3DRS_ZBIAS, 0);
}
unsigned port_mip_blend;
void port_phase(int id)
{
	{ /* where textures jump from one mipmap to the next the step can be seen on coarse grain, on sand most of all. O_blended_mipmaps:
		 1 grain of the level, 2 its base texture, 4 transparent things, 8 all others */
		int b = port_opt[O_blended_mipmaps];
		port_mip_blend = id == P_diffuse_textures                         ? (b & 1 ? 14 : 0) | (b & 2 ? 1 : 0)
			: id == P_lightmaps                                           ? (b & 1 ? 1 : 0) | (b & 2 ? 2 : 0)
			: id == P_transparent || id == P_glass || id == P_reflections ? (b & 4 ? 15 : 0)
			: b & 8                                                       ? 15
																		  : 0;
	}
	int i, on = 0,
		   rate = port_opt[O_block_phases] | (port_step ? 0x10c71 : 0) |
		(port_level == 0                      ? 0
				: port_level == 1             ? port_opt[O_block_phases_step2]
				: PORT_1080 && !PORT_TRUE1080 ? 0x3ffff /* the blocks are only as large as single dots at 540 lines */
											  : port_opt[O_block_phases_step3]);
	port_in_holes = 0;
	if (!port_native) return;
	on = (rate & port_block_bits[id]) != 0;
	if (on &&
		(global_window_parameters.rasterizer_target != _rasterizer_target_render_primary ||
			global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0 != 640 ||
			global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0 != 480))
		on = 0;
	if (on != port_block) port_block_set(on);
	{ /* a sharper mipmap for textures shaded in blocks */
		static int was;
		int sharp = on && id == P_diffuse_textures ? port_opt[O_block_sharpness] : 0;
		float b = sharp * -.25f;
		if (sharp != was)
		{
			was = sharp;
			for (i = 0; i < 4; i++) IDirect3DDevice8_SetTextureStageState(global_d3d_device, i, D3DTSS_MIPMAPLODBIAS, *(unsigned long *)&b);
		}
	}
}
int port_full_window(void)
{
	return port_native && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary &&
		global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0 == 640 &&
		global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0 == 480;
}
/* the same for one player's part of a split screen */
int port_player_window(void)
{
	return port_full_window() || (WINDOW_SAVING(8) && port_native && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary);
}
int port_sky_now;
void port_sky_depth(int on)
{
	/* as rasterizer_set_target */
	rectangle2d const *b = &global_window_parameters.camera.viewport_bounds;
	D3DVIEWPORT8 v = { b->x0 * PORT_OUT_W / 640, b->y0 * PORT_OUT_H / 480, (b->x1 - b->x0) * PORT_OUT_W / 640, (b->y1 - b->y0) * PORT_OUT_H / 480,
		on ? 1.f : 0.f, on ? 1.f : PORT_FAR };
	port_sky_now = on;
	IDirect3DDevice8_SetViewport(global_d3d_device, &v);
	port_band_again();
}
static struct port_tile port_tiles[4];
void __stdcall port_BlockUntilIdle(void) __asm__("?KickOffAndWaitForIdle@D3D@@YGXXZ");
/* 1920x1080: Direct3D leaves these two buffers without tiles. They lie one behind the other and are 67.5 rows of blocks each, 135 rows
   together: one tiled area over both never ends inside a row */
enum { ONE_SCREEN_SIZE = 4096 * 1088 };
/* 1920x1080 leaves almost nothing for textures, so there it has ONE screen buffer, of 16 bits. The picture is drawn in memory of its own, in
   32 bits. When it is finished the chip waits for the start of a refresh and copies it to the screen in 5 ms, in front of the line the
   television is being sent (33 ms from top to bottom, 16 when interlaced): nobody sees half a picture. Direct3D has two buffers at least:
   both get the address of the first, and the memory of the second goes to the textures (texture_pieces_code.h) */
static void port_one_screen_start(void)
{
	unsigned long *s = D3D_DEVICE + D3D_BUFFERS / 4, a = s[1] < s[7] ? s[1] : s[7], b = s[1] < s[7] ? s[7] : s[1];
	if (!port_one_screen) return;
	if (b - a != 4096 * 1080)
	{
		port_log("1080: screen buffers at %08X %08X, both are kept", a, b);
		return;
	}
	s[1] = s[7] = a;
	port_spare_screen = (a | 0x80000000) + ONE_SCREEN_SIZE;
	port_spare_screen_size = 2 * 4096 * 1080 - ONE_SCREEN_SIZE;
	port_log("1080: one screen buffer at %08X, %u KB for textures", a, port_spare_screen_size >> 10);
}
/* Stellar's "Force 1080p30" lets the reading of the next picture begin one line too late: the television showed 16 dots of the end again and
   again as its first line, then our picture one line too low, without its last line. One line earlier it is right.
   And Direct3D believes that this mode is interlaced: whenever the encoder says "odd field" it shows the buffer from its second line on, and
   the last line is then the first one of the memory behind it. These are whole pictures, so that is switched off.
   Only for exactly these numbers; the console sets them anew with every mode */
static int port_lines_right;
static void port_first_line(void)
{
	static int done;
	if (done || !PORT_1080 || !port_native) return;
	done = 1;
	if (CHIP_REGISTER(CHIP_LINES) == 1079 && CHIP_REGISTER(CHIP_LINES_TOTAL) == 1124 && CHIP_REGISTER(CHIP_LINES_RESTART) == 1083 && CHIP_REGISTER(CHIP_LINES_SYNC) == 1083)
	{
		CHIP_REGISTER(CHIP_LINES_RESTART) = 1082;
		D3D_DEVICE[(D3D_MINIPORT + D3D_MINIPORT_FLAGS) / 4] &= ~(unsigned long)D3D_FLAG_FIELDS;
		port_lines_right = 1;
	}
	port_log("1080: lines %lu of %lu, the next picture begins in %lu", CHIP_REGISTER(CHIP_LINES) + 1, CHIP_REGISTER(CHIP_LINES_TOTAL) + 1, CHIP_REGISTER(CHIP_LINES_RESTART));
}
static void port_tile1080(void)
{
	static int on;
	struct port_tile t = { 0, 0, 0, 4096, 0, 0 };
	unsigned long *s = D3D_DEVICE + D3D_BUFFERS / 4, a = s[1], b = s[7], pitch = PORT_TRUE1080 ? 8192 : 4096, one = pitch * 1080;
	if (!PORT_1080 || !port_native || on == port_opt[O_one_tile_1080] || port_second_screen) return;
	on = port_opt[O_one_tile_1080];
	if (port_one_screen)
	{ /* one buffer, its tiles 8 lines longer than the picture */
		if (a & 0x3fff) return;
		port_BlockUntilIdle();
		t.memory = (void *)(a | 0x80000000);
		t.size = ONE_SCREEN_SIZE;
		port_SetTile(3, on ? &t : 0);
		port_tiles[3] = t;
		/* the chip reads a little past the last line, and shows those 16 dots again and again as the first line of the next picture: black.
		   Through the window at F0000000, where the lines lie as the television gets them */
		memset((char *)(a | 0xF0000000) + 4096 * 1080, 0, ONE_SCREEN_SIZE - 4096 * 1080);
		if (!on) port_tiles[3].memory = 0;
		port_surface_again();
		return;
	}
	if (a > b)
	{
		a = b;
		b = s[1];
	}
	if (b - a != one || a & 0x3fff)
	{
		port_log("1080: buffers at %08X %08X, no tiles", a, b);
		return;
	}
	port_BlockUntilIdle();
	t.memory = (void *)(a | 0x80000000);
	t.size = 2 * one;
	t.pitch = pitch;
	port_SetTile(3, on ? &t : 0);
	port_tiles[3] = t;
	if (!on) port_tiles[3].memory = 0;
	port_log("1080: tiles %s at %08X", on ? "on" : "off", a);
	port_surface_again();
}
/* True 1080p leaves textures too little memory for a film (6 MB) or the copying of a map (5.3 MB). Neither needs depth, so they get its 8.7
   MB. Its tiles are off meanwhile: the chip reads the pictures of a film from there. Until port_depth_back nobody may draw with depth or
   clear it: rasterizer_set_target, port_after_present and the loading screen ask port_depth_lent */
int port_depth_lent;
void port_large_pause(void);
void *port_depth_lend(unsigned long size)
{
	struct port_tile *t = &port_tiles[1];
	unsigned long *d = D3D_DEVICE;
	if (!PORT_TRUE1080 && !port_one_screen || !port_native || port_depth_lent || !t->memory || size > t->size) return NULL;
	port_depth_lent = 1;
	IDirect3DDevice8_SetRenderTarget(global_d3d_device, *(IDirect3DSurface8 **)((char *)d + D3D_RENDER_TARGET), NULL);
	port_surface_again();
	port_BlockUntilIdle();
	port_SetTile(1, 0);
	XPhysicalProtect(t->memory, t->size, PAGE_READWRITE);
	__asm__ volatile("wbinvd");
	port_log("depth buffer lent, %u KB of %u", size >> 10, t->size >> 10);
	return t->memory;
}
void port_depth_back(void)
{
	struct port_tile *t = &port_tiles[1];
	if (!port_depth_lent) return;
	port_BlockUntilIdle();
	port_large_pause(); /* large pages switched on meanwhile would keep a cached view of it, and the zeros in the cache would come out over
	                       the new depth */
	__asm__ volatile("wbinvd");
	XPhysicalProtect(t->memory, t->size, PAGE_READWRITE | PAGE_WRITECOMBINE);
	memset(t->memory, 0, t->size);
	port_SetTile(1, t);
	port_depth_lent = 0;
	port_log("depth buffer back");
}
static void port_experiments(void)
{
	port_first_line();
	port_tile1080();
	static int lod, z, c;
	int i;
	float b;
	if (lod != port_opt[O_test_mipmap_bias])
	{
		lod = port_opt[O_test_mipmap_bias];
		b = lod * .25f;
		for (i = 0; i < 4; i++) IDirect3DDevice8_SetTextureStageState(global_d3d_device, i, D3DTSS_MIPMAPLODBIAS, *(unsigned long *)&b);
	}
	if (z != port_opt[O_test_depth_tile] || c != port_opt[O_test_color_tile])
	{
		struct port_tile t = port_tiles[1], u = port_tiles[2];
		z = port_opt[O_test_depth_tile];
		c = port_opt[O_test_color_tile];
		port_BlockUntilIdle();
		port_SetTile(1, 0);
		port_SetTile(2, 0);
		if (z == 1) t.flags = 0x80000001; /* 0 compressed, 1 plain depth tile, 2 none */
		if (z != 2) port_SetTile(1, &t);
		if (!c && u.memory) port_SetTile(2, &u);
	}
}

#include "port/display/buffer_placement.h"
#include "port/display/row_ends.h"
static void *port_target(IDirect3DSurface8 *s, unsigned long format, unsigned long tile, unsigned long flags)
{
	unsigned long pitch = port_narrow && tile == 2 ? PORT_COLOR_PITCH
		: port_native                              ? PORT_DEPTH_PITCH
												   : RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH * 4;
	unsigned long size = (pitch * (port_native ? PORT_BUFFER_H : RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT) + 0x3fff) & ~0x3ffful;
	struct port_tile t = { flags, 0, size, pitch, 0, 0 };
	t.memory = CHIP_MEMORY(size + port_placement_extra(tile, pitch, size), 0x4000);
	if (!t.memory) return 0;
	memset(t.memory, 0, size);
	memset(s, 0, sizeof *s);
	s->Common = 0x1050000 | 0x100; /* a surface that is never released */
	s->Data = PHYSICAL(t.memory);
	s->Format = (RASTERIZER_TARGET_RENDER_PRIMARY_FORMAT & ~0xff00ul) | format << 8;
	s->Size = port_narrow && tile == 2 ? PORT_PRIMARY_SIZE : PORT_DEPTH_SIZE;
	port_SetTile(tile, &t); /* what Direct3D does for its own buffers */
	port_tiles[tile] = t;
	return t.memory;
}

/* the drawn part of one of Direct3D's own screen buffers, which change places at every Present */
static IDirect3DSurface8 port_middle, *port_whole;
void port_middle_of(IDirect3DSurface8 *to, IDirect3DSurface8 const *whole)
{
	memset(to, 0, sizeof *to);
	to->Common = 0x1050000 | 0x100;
	to->Format = whole->Format;
	to->Size = PORT_PRIMARY_SIZE;
	to->Data = whole->Data + port_side * (PORT_COLOR16 ? 2 : 4);
}
static int port_create_targets(int float_z)
{
	void *c, *z;
	port_mem("device created");
	port_one_screen_start();
	if (port_side && port_native)
	{
		port_whole = global_d3d_surface_render_primary;
		port_middle_of(&port_middle, port_whole);
		global_d3d_surface_render_primary = &port_middle;
	}
	c = port_native && !port_narrow ? (void *)global_d3d_surface_render_primary->Data : port_target(&port_color, D3DFMT_LIN_A8R8G8B8, 2, 0);
	if (c && port_one_screen && port_opt[O_texture_room] & 2 &&
		!row_ends_give(c, PORT_COLOR_PITCH, port_tiles[2].size, PORT_OUT_W * 4))
		c = 0;
	z = port_target(&port_depth, float_z ? 47 : 46, 1, 0x84000001); /* compressed depth */
	port_mem("targets created");
	port_log("targets %08X %08X, Direct3D front buffer format %08X size %08X", c, z, global_d3d_surface_render_primary->Format,
		global_d3d_surface_render_primary->Size);
	if (!c || !z) return 0;
	port_placement_depth();
	IDirect3DDevice8_SetRenderTarget(
		global_d3d_device, port_native && !port_narrow ? global_d3d_surface_render_primary : &port_color, &port_depth);
	return 1;
}

static void port_draw_overlay(IDirect3DSurface8 *screen);
/* from the narrow picture (32 bits) to a screen buffer (16) and back. The chip must have finished the dots of the one before it hears of
   the other, and the format goes out once more with the rest */
static void port_narrow_target(IDirect3DSurface8 *s, unsigned long format)
{
	unsigned long *d = D3D_DEVICE, *p;
	int safe = port_opt[O_test_stretch] < 1000;
	if (safe)
	{
		p = D3D_START_PUSH(d);
		*p++ = CHIP_COMMAND(CHIP_WAIT_FOR_IDLE, 1);
		*p++ = 0;
		*d = (unsigned long)p;
	}
	IDirect3DDevice8_SetRenderTarget(global_d3d_device, s, NULL);
	port_surface_again();
	if (safe)
	{
		p = D3D_START_PUSH(d);
		*p++ = CHIP_COMMAND(CHIP_SURFACE_FORMAT, 1);
		*p++ = format;
		*p++ = CHIP_COMMAND(CHIP_WAIT_FOR_IDLE, 1);
		*p++ = 0;
		*d = (unsigned long)p;
	}
}
#ifndef PORT_PLAYER
extern volatile unsigned port_count_cost[4];
#define COUNT_TIME(n) \
	do { \
		unsigned t_ = processor_clock(); \
		port_count_at[n] = t_; \
		if (n == 3) \
		{ \
			port_count_cost[0] += t_ - port_count_at[0]; \
			port_count_cost[1] += port_count_at[2] - port_count_at[1]; \
			port_count_cost[2]++; \
		} \
	} while (0)
static unsigned port_count_at[4];
#else
#define COUNT_TIME(n) (void)0
#endif
#include "port/display/early_copy.h"
static void port_to_screen(void);
static void port_scale_to_screen(void)
{
	extern int port_late, port_unsynced;
	int now = port_opt[O_present_at_once] == 2 ||
		(port_opt[O_present_at_once] && port_late && port_opt[O_test_benchmark] &&
			port_opt[O_test_fixed_step] <
				100); /* only the benchmark shows late pictures at once: in play every picture waits for the screen, no cut across it */
	D3D_DEVICE[D3D_PRESENT_INTERVAL / 4] = now ? D3DPRESENT_INTERVAL_IMMEDIATE : D3DPRESENT_INTERVAL_ONE; /* read by every Present */
	if (PORT_1080)
		D3D_DEVICE[D3D_PRESENT_INTERVAL / 4] = (now = port_opt[O_present_at_once] == 2)
			? D3DPRESENT_INTERVAL_IMMEDIATE
			: D3DPRESENT_INTERVAL_ONE; /* two buffers only: a picture shown before the refresh is half drawn */
	port_unsynced += now;
	if (!port_one_screen || port_second_screen) port_to_screen(); /* else after Present: with one buffer the refresh it waits for is the moment to begin */
}
/* squares of one texture, both in dots of a picture that is `to` wide */
static void port_screen_states(int to)
{
	real c[VSH_CONSTANTS__SCREENPROJ_COUNT][4] = { { 2.f / to, 0.f, 0.f, port_narrow ? -1.f : -1.f - 1.f / to },
		{ 0.f, -2.f / PORT_OUT_H, 0.f, port_narrow ? 1.f : 1.f + 1.f / PORT_OUT_H }, { 0.f, 0.f, 0.f, .5f }, { 0.f, 0.f, 0.f, 1.f },
		{ 1.f, 1.f, 0.f, 1.f } };
	D3DPIXELSHADERDEF ps;
	SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
	SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_NONE);
	SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
	SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
	SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
	SetRenderStateSmart(D3DRS_ZBIAS, 0);
	rasterizer_set_vertex_shader_permutation(
		_vertex_shader_screen, _rasterizer_vertex_type_dynamic_screen, _screen_vertex_shader_permutation_screen);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, c, VSH_CONSTANTS__SCREENPROJ_COUNT);
	memset(&ps, 0, sizeof ps);
	ps.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	ps.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	ps.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	ps.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_set_pixel_shader(&ps);
}
/* The copy to the one screen buffer, dot for dot, in blocks: the chip's tiles are 64 x 16 dots of the picture and 128 x 16 of the screen, and
   a triangle over the whole width leaves each of them after a few dots and comes back for the next lines. The television is being sent the
   screen from the top meanwhile, so the blocks go from left to right and then down, never a column at a time: the first rows are low, and
   the copy (about 5 us a line) gets further ahead of the television (15 or 30 us a line) from then on */
static __attribute__((noinline)) void port_copy_blocks(int w, int h, int side, int block)
{
	int x, y, high, i;
	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST);
	for (y = 0; y < h; y += high)
	{
		high = MIN(y < 64 ? 16 : 64, h - y);
		for (x = 0; x < w; x += block)
			for (i = 0; i < 4; i++)
			{
				int const at = i == 1 || i == 2 ? MIN(x + block, w) : x, down = i >= 2 ? y + high : y;
				IDirect3DDevice8_SetVertexData2s(global_d3d_device, D3DVSDE_SPECULAR, at, down);
				IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, side + at, down);
			}
	}
	IDirect3DDevice8_End(global_d3d_device);
}
static void port_to_screen(void)
{
	IDirect3DSurface8 *screen;
	COUNT_TIME(0);
	int const to = port_narrow ? PORT_SCREEN_W : PORT_OUT_W, side = port_narrow ? port_narrow_side : 0, copy = !port_native || port_narrow;
	D3DVIEWPORT8 v = { 0, 0, to, PORT_OUT_H, 0.f, PORT_FAR };
	int bands = 1, up = port_second_screen == 2;
	static IDirect3DSurface8 higher;
	short const w = port_narrow ? PORT_OUT_W : RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH,
				h = port_narrow ? PORT_OUT_H : RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT;
	int i;

	if (port_one_screen)
	{ /* the counter goes into the picture: after the copy the television has its lines already */
		v.Width = PORT_OUT_W;
		port_screen_states(PORT_OUT_W);
		port_narrow_target(&port_color, 0x0128);
		IDirect3DDevice8_SetViewport(global_d3d_device, &v);
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
		port_draw_overlay(&port_color);
		IDirect3DDevice8_SetTexture(global_d3d_device, 0, NULL);
		if (!side && !port_lines_right)
		{ /* other numbers than port_first_line knows: the dots that may come back as the first line are black */
			D3DRECT dots = { PORT_OUT_W - 16, PORT_OUT_H - 2, PORT_OUT_W, PORT_OUT_H };
			IDirect3DDevice8_Clear(global_d3d_device, 1, &dots, D3DCLEAR_TARGET, 0, 1.f, 0);
		}
		v.Width = to;
	}
	if (port_narrow)
	{ /* the picture is finished in memory of its own. Only the copy needs a screen buffer that is off the screen, so the chip waits here
		 and not, as Direct3D has it, before the picture: until then it was already at work, and a quick picture's spare time covers a slow
		 one after it, as with three buffers */
		unsigned long *d = D3D_DEVICE, *p;
		port_stamp(P_wait);
		if (early_copy_ask()) bands = 8;
		p = D3D_START_PUSH(d);
		*p++ = CHIP_COMMAND(CHIP_FLIP_STALL, 1);
		*p++ = 0;
		*d = (unsigned long)p;
	}
	port_stamp(P_scale);
	IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &screen);
	rasterizer_set_target_as_texture(0, _rasterizer_target_render_primary, 0);
	port_screen_states(to);
	if (up)
	{ /* shown from the line before the one the copy begins with */
		higher = *screen;
		higher.Common = 0x1050000 | 0x100;
		higher.Data += 4096;
	}
	if (port_narrow)
		port_narrow_target(up ? &higher : screen, 0x0123);
	else
	{
		IDirect3DDevice8_SetRenderTarget(global_d3d_device, port_whole ? &port_middle : screen, NULL);
		port_surface_again();
	}
	IDirect3DDevice8_SetViewport(global_d3d_device, &v);
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
	if (copy)
	{
		static int sides = 8;
		if (side && sides)
		{
			sides--;
			IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET, 0, 1.f, 0);
		}
		int n = port_opt[O_stretch_1080] % 100, k, m = port_opt[O_test_stretch] % 1000;
		int const same_size = port_one_screen && w == to - 2 * side && h == PORT_OUT_H;
		if (n < 1) n = 1;
		/* 32 bits to 16: without it the sky shows steps */
		if (port_narrow) SetRenderStateSmart(D3DRS_DITHERENABLE, port_opt[O_stretch_1080] / 100 % 2 == 0);
		if (port_narrow && (port_opt[O_stretch_1080] >= 200 || (same_size && port_opt[O_screen_copy_1080] & 1)))
		{
			SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
			SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
		}
		if (same_size && port_opt[O_screen_copy_1080] & 6)
		{
			port_copy_blocks(w, h, side, port_opt[O_screen_copy_1080] & 2 ? 64 : 128);
			n = 0;
		}
		for (k = 0; k < n; k++)
		{
			int band;
			for (band = 0; band < bands; band++)
			{
				IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
				for (i = 0; i < 4; i++)
				{
					int at = k + (i == 1 || i == 2), low = band + (i >= 2);
					IDirect3DDevice8_SetVertexData2s(global_d3d_device, D3DVSDE_SPECULAR, w * at / n, h * low / bands);
					IDirect3DDevice8_SetVertexData2s(
						global_d3d_device, VSDE_VERTEX, side + (to - 2 * side) * at / n, PORT_OUT_H * low / bands - up);
				}
				IDirect3DDevice8_End(global_d3d_device);
			}
			if (port_narrow && k == n - 1 && m-- > 0)
			{
				port_narrow_target(&port_color, 0x0128);
				port_narrow_target(up ? &higher : screen, 0x0123);
				IDirect3DDevice8_SetViewport(global_d3d_device, &v);
				k = -1;
			}
		}
		if (port_narrow) SetRenderStateSmart(D3DRS_DITHERENABLE, FALSE);
	}
	port_stamp(P_overlay);
	COUNT_TIME(1);
	if (!port_one_screen) port_draw_overlay(port_narrow ? screen : port_whole ? &port_middle : screen);
	COUNT_TIME(2);
	IDirect3DDevice8_SetTexture(global_d3d_device, 0, NULL);
	IDirect3DSurface8_Release(screen);
	/* Present tells the chip to wait until the new buffer has left the screen only when the target is Direct3D's own back buffer
	   (0x18562e). With the middle as the target there was no wait: the next picture was drawn into the one being shown */
	if (port_whole)
	{
		IDirect3DDevice8_SetRenderTarget(global_d3d_device, port_whole, NULL);
		port_surface_again();
	}
	if (port_narrow) port_narrow_target(&port_color, 0x0128); /* and here no such wait: it stands before the copy */
	COUNT_TIME(3);
}

#include "port/display/frame_counter.h"
#ifndef PORT_PLAYER /* lines of text for tests */
#include "port/test/debug_font.h"
static void port_text(float x, float y, float k, unsigned long color, char const *t)
{
	for (; *t; t++, x += 10.f * k)
	{
		int c = *t - 32, u = c % 16 * 12, v = c / 16 * 20, i;
		if (c <= 0 || c > 94) continue;
		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
		for (i = 0; i < 4; i++)
		{
			int right = i == 1 || i == 2, low = i >= 2;
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, D3DVSDE_SPECULAR, u + right * 12, v + low * 20);
			IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, x + right * 12 * k, y + low * 20 * k);
		}
		IDirect3DDevice8_End(global_d3d_device);
	}
}
#endif
/* follows port_scale_to_screen: same shader and coordinates (screen pixels) */
int port_overlay_fps(void);
static void port_draw_overlay(IDirect3DSurface8 *screen)
{
	if (port_opt[O_frame_counter] < 1 || PORT_COUNTER_AWAY || (!port_count.made && !port_count_make()) || port_count.made < 0) return;
	if (port_loading_now) port_count_keep(screen);
	SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
	SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE); /* as the game's own displays: their light is added to what they let through */
	SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	port_count_draw(port_overlay_fps());
#ifndef PORT_PLAYER
	if (port_opt[O_frame_counter] > 1)
	{
		static IDirect3DBaseTexture8 font;
		char b[80];
		int i;
		if (!font.Data)
		{
			unsigned short *m = CHIP_MEMORY(192 * 120 * 2, 0x1000);
			if (!m)
			{
				port_opt[O_frame_counter] = 1;
				return;
			}
			for (i = 0; i < 192 * 120; i++)
			{ /* yellow with a dark outline */
				int ink = port_font[i] >> 4, a = port_font[i] & 15;
				m[i] = a << 12 | ink << 8 | (ink * 14 / 15) << 4;
			}
			port_count_texture(&font, m, 192, 120, 192 * 2, D3DFMT_LIN_A4R4G4B4);
		}
		IDirect3DDevice8_SetTexture(global_d3d_device, 0, &font);
		for (i = 1; port_overlay_line(i, b, sizeof b); i++) port_text(150.f, 10.f + 20.f * (i - 1), 1.f, 0, b);
	}
#endif
}

static int port_bars = 8; /* the sides are made black in every buffer, then never touched again */
#include "port/display/third_buffer.h"
#include "port/display/second_screen.h"
int port_presents;
static void port_after_present(void)
{
	D3DVIEWPORT8 v = { 0, 0, RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH, RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT, 0.f, 1.f };
	port_presents++;
	if (port_one_screen && !port_second_screen)
	{
		port_to_screen();
		IDirect3DDevice8_KickPushBuffer(global_d3d_device);
	}
	if (port_hd)
	{
		port_third_buffer_after_present();
		port_placement_depth();
		port_placement_depth_1080();
		port_placement_shadow();
	}
	if (port_whole)
	{
		if (port_bars)
		{
			D3DVIEWPORT8 all = { 0, 0, PORT_SCREEN_W, PORT_OUT_H, 0.f, 1.f };
			port_bars--;
			IDirect3DDevice8_SetRenderTarget(global_d3d_device, port_whole, NULL);
			port_surface_again();
			IDirect3DDevice8_SetViewport(global_d3d_device, &all);
			IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET, 0, 1.f, 0);
		}
		port_middle_of(&port_middle, port_whole);
	}
	if (port_hd)
	{
		IDirect3DDevice8_SetRenderTarget(global_d3d_device, port_native && !port_narrow ? global_d3d_surface_render_primary : &port_color,
			port_depth_lent ? NULL : &port_depth);
		port_surface_again();
		if (port_native)
		{
			v.Width = PORT_OUT_W;
			v.Height = PORT_OUT_H;
		}
		IDirect3DDevice8_SetViewport(global_d3d_device, &v);
	}
	port_experiments();
	port_frame_end();
}
