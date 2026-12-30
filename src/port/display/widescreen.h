/* 16:9 output on the game's 640x480 frame (anamorphic). With WIDE undefined every factor is neutral. */
#ifndef PORT_WIDE_H
#define PORT_WIDE_H
#ifdef WIDE
#define PORT_WIDE port_wide /* how much wider the picture is than 4:3 */
#define PORT_PRESENT_WIDE 0x10ul /* D3DPRESENTFLAG_WIDESCREEN */
#else
#define PORT_WIDE 1.f
#define PORT_PRESENT_WIDE 0ul
#endif
#ifdef OUT480 /* test build: the same path at 640x480 progressive, 16:9 by the television's setting */
#define PORT_OUT_W 640
#define PORT_OUT_H 480
#else
#define PORT_OUT_W port_out_w /* chosen at the start: display_settings.c */
#define PORT_OUT_H port_out_h
#endif
/* 1920x1080: the console's interlaced mode, which Stellar ("Force 1080p30") sends as 30 whole pictures per second. 16-bit colour, less sound
   and fewer textures kept, or it does not fit */
#define PORT_1080 (PORT_OUT_H == 1080)
extern int port_narrow; /* 1920x1080 in 16:9: drawn into a picture of our own, so many dots wide, and stretched to the screen at the end */
extern int port_color16;
extern int port_one_screen; /* 1920x1080: one screen buffer, output.h */
extern int port_presents;
extern int port_second_screen;
int port_second_screen_set(int on); /* second_screen.h */
extern unsigned long port_spare_screen, port_spare_screen_size; /* the memory of the other */
extern unsigned long port_spare_ends, port_spare_ends_size; /* row_ends.h */
#define PORT_TRUE1080 (PORT_1080 && !port_narrow && !port_color16) /* 1920 dots, 32 bits, textures in full: what 1080P in the menu is */
extern int port_depth_lent;
void *port_depth_lend(unsigned long size);
void port_depth_back(void); /* output.h: films and the copying of maps work in the depth buffer */
/* what is drawn into; the narrow picture has 32 bits, because water, metal and glass keep how much they reflect in the alpha of the picture
   and 565 has none */
#define PORT_COLOR16 (PORT_1080 && port_color16)
#define PORT_SOUND_CACHE 0x400000
extern long port_sound_cache_bytes; /* fixed once, in physical_memory_allocate */
#define PORT_SOUND_CACHE_NOW port_sound_cache_bytes
/* A 4:3 picture in a mode that is always 16:9 (all but 480 lines) is drawn in the middle of the screen's buffers: PORT_OUT_W is what is
   drawn, port_screen_w the lines on the screen, port_side the dots left free on the left, a multiple of 128 bytes: with 448 the chip
   stopped */
#ifdef OUT480
#define PORT_SCREEN_W PORT_OUT_W
#else
#define PORT_SCREEN_W port_screen_w
#endif
/* the chip's tiles come in a few widths only */
#define PORT_TILE_PITCH(w) \
	((w) <= 640 ? 2560 : (w) <= 768 ? 3072 : (w) <= 896 ? 3584 : (w) <= 1024 ? 4096 : (w) <= 1280 ? 5120 : (w) <= 1536 ? 6144 : 8192)
#define PORT_DEPTH_PITCH PORT_TILE_PITCH(PORT_OUT_W) /* fitted to what is drawn: less memory for a 4:3 picture in a wide mode */
#define PORT_NARROW_PITCH(w) PORT_TILE_PITCH(w)
#define PORT_COLOR_PITCH (port_narrow ? PORT_NARROW_PITCH(port_narrow) : PORT_COLOR16 ? 4096 : PORT_TILE_PITCH(PORT_SCREEN_W))
#define PORT_BUFFER_H (PORT_OUT_H + 15 & ~15) /* lines in memory: the chip keeps pictures in blocks of 16 */
#define PORT_SQUEEZE (1.f / PORT_WIDE)
#ifdef __cplusplus
extern "C" {
#endif
extern float port_anchor; /* side a 2D element keeps to: -1 left, 0 centre, 1 right */
extern int port_anchor_locked; /* ignore the corner of the next elements */
extern int port_keep_shape; /* do not stretch full-screen quads (4:3 movies) */
extern unsigned long port_present_flag;
extern int port_hd; /* output is 1280x720, scaled up from the 640x480 frame */
extern int port_texture_pages; /* texture cache size in 16 KB pages (the game: 1408) */
#define PORT_HD_TEXTURE_PAGES 1008 /* makes room for the 1280x720 buffers */
#ifndef PAGES1080
#define PAGES1080 580 /* loading screens need 300 KB free */
#endif
#ifdef COUNTING
#define PORT_NATIVE_TEXTURE_PAGES 742 /* room for the counters */
#else
#ifndef PAGES_LESS
#define PAGES_LESS 0
#endif
/* same, with a 1280x720 depth buffer */
#define PORT_NATIVE_TEXTURE_PAGES \
	(PORT_TRUE1080 ? PAGES1080 - 540 /* two screen buffers of 8640 KB, not 4320 */ : PORT_1080 ? PAGES1080 : 932 - PAGES_LESS)
#endif
extern int port_native; /* the game itself draws 1280x720 pixels, in its own 640x480 coordinates */
extern float port_sx, port_sy; /* screen pixels per game pixel */
extern float port_alpha; /* how far the drawn moment is between the last two ticks (1 = at the last) */
void port_before_tick(void);
void port_bench_mark(int);
unsigned long *port_sound_seed(void);
void port_between_ticks(float);
void port_after_drawing(void);
void port_trace(void const *camera, void const *forward);
void port_log(char const *, ...);
void port_lists_clear(void);
void port_draw_list(unsigned long, unsigned long, unsigned short const *);
void port_mem(char const *);
#ifdef __cplusplus
}
#endif
/* a quarter of 854 dots is 427: its middle lies between two dots, and letters set there showed the edge of their neighbour on the sheet */
#define PORT_HALF_DOT(w, anchor) (PORT_SCREEN_W == 854 && PORT_SQUEEZE != 1.f && (w) == 320.f && (anchor) == 0.f ? 1.f / 427.f : 0.f)
/* clip-space x = PORT_CLIP_SCALE * pixel + PORT_CLIP_BIAS */
#define PORT_CLIP_SCALE(w, k) (2.f / (w) * (k))
#define PORT_CLIP_BIAS(w, offset, k, anchor) \
	((k) * ((offset) - 1.f) + (1.f - (k)) * (anchor) - (PORT_SCREEN_W == 854 ? PORT_SQUEEZE : 1.f) / (w) + PORT_HALF_DOT(w, anchor))
#include "port/system/port.h"
#ifdef BENCH_TRACE
#define PORT_TRACE(n) port_bench_mark(n)
#else
#define PORT_TRACE(n)
#endif
#endif
