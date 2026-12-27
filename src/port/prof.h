#pragma once
/* phases of a frame; the names in live.py are read from here */
enum port_phase {
	P_loop, P_simulate, P_camera, P_render_setup, P_visibility, P_sky, P_weapon_lights_setup, P_objects, P_lightmaps, P_shadows, P_lights_diffuse,
	P_decals, P_diffuse_textures, P_decals2, P_lights_specular, P_specular_lightmaps, P_reflection_masks, P_reflections, P_glass, P_fog, P_particles, P_transparent,
	P_detail_objects, P_fog_screen, P_lens_flares, P_hud, P_menus_movies, P_end_window, P_scale, P_overlay, P_wait, P_present, NUMBER_OF_PORT_PHASES };
/* switches that can be changed while the game runs (live.py set <name> <value>) */
enum port_option { O_overlay, O_stamps, O_mip, O_point, O_noblend, O_zalways, O_lod, O_zlayout, O_clayout, O_notex, O_nostencil, O_combiners, O_rate, O_zfix, O_fps60, O_ahead, O_noclear, O_skip, O_sharp, O_governor, O_merge, O_cut, O_tear, O_sample, O_models, O_skylast, O_shadow_px, O_large, O_count, O_gpuclock, O_fan, O_fixed, O_bot, O_bench, O_core, O_groups, O_trim, O_vs, O_surf, O_same, O_pose, O_lists, O_lead, O_x0, O_x1, O_x2, O_x3, O_x4, O_x5, O_x6, O_x7, O_x8, O_x9, O_x10, O_x11, O_x12, O_x13, O_x14, O_x15, O_x16, O_x17, O_x18, O_x19, O_x20, O_x21, O_x22, O_x23, O_x24, O_x25, O_x26, O_x27, O_x28, O_x29, O_x30, O_sound30, O_draw3_slots, O_model4off /* 1 shadow list, 2 bones in one pass, 4 balls: off */, O_pair4_sound, O_world4_kept, O_tags4, O_level4, O_blendmips, O_rate1, O_rate2, O_calmgov, O_look, O_place5_depth, O_place5_shadow, O_flow5_same /* do not send again what the chip already has (port/flow5_chip.h): 1 constants, 2 viewport and program mode, 4 where corners lie, 8 texture state, 16 lights, 32 textures */, O_flow5_blips /* all marks of the motion sensor in one draw */, O_ground5_fog, O_body5_pieces /* stretches of models that cannot be seen are left out. To find out what costs what: 2 the looking only, drawn as ever; 3 drawn from the new lists, nothing left out */, O_body5_none /* parts of which nothing can be seen: no commands at all */, O_small6 /* small6.h */, O_smoke5_z /* soft smoke plainly where nothing is near it */, O_pace6_log, O_pace6_save /* 1 checkpoints behind the game, 3 and its time goes on */, O_pace6_reads, O_pace6_quiet, O_lamp5_lit, O_lamp5_shade, O_lamp5_riders, O_tight /* tight.py: from so much chip time (0.1 ms) on the savings that cost the processor something */, O_mind6_solid, O_mind6_known, O_mind6_filter, O_scene6 /* see port/scene6.h */, O_draw6 /* draw6_on.h: 1 corner programs jumped to, 2 places of corners from a table, 4 no light is not sent twice */, O_step6_ground, O_step6_packs, O_smoke5_particles, O_trans7 /* trans7_on.h */, O_part7_update /* part7_update.h */, O_model7 /* model7_on.h: 1 constants, 2 texture state, 4 reading ahead without waiting */, O_mind7_tail /* mind7_tail.h */, O_mind7_packs /* mind6_line takes the spheres of step6_packs.h */, O_mind7_flood /* path.c: a search without a destination goes only as far as it is asked */, O_aim7_find /* aim7_find.h */, O_coll7 /* 1 the ground under bipeds that hardly move is kept (coll7_kept.h), 2 models' trees fetched ahead */, O_obj7_lights /* lights of moving objects: 1 their place in the lists of the clusters (obj7_again.h), 2 where they are (obj7_lamp.h) */, O_vis7, O_chip7_hidden /* models wholly behind the level are not drawn: chip7_hidden.h */, O_page8 /* start only: port/page8_code.h */, O_slim8 /* at a map load: port/slim8_pack.h */, O_sound8_big, O_sound8_size, O_sound8_pages, O_sound8_wait, O_state8, O_third8, O_corners8, O_probe8, O_bsp8 /* collision data in half the room, at a level load: port/bsp8_node.h */, O_lend8 /* start only: port/lend8.h */, O_tex8_runs /* before a level loads: port/tex8.h */, O_tile1080 /* the two 1920x1080 buffers in one tiled area: hd.h */, O_narrow /* start only: 1920x1080 drawn so many dots wide and stretched at the end: hd.h */, O_copy8 /* the stretch to 1920: 1..99 upright strips, +100 without dither, +200 nearest dot (to measure) */, O_stress8 /* test: so many switches more between the narrow picture and the screen in each picture; +1000 without the safe way */, O_disk9_log /* waits over 5 ms with file and size: port/disk9_log.h */, O_disk9_room /* a checkpoint finds room for its copies more easily: xbox_texture_cache.c */, O_disk9_ahead /* 1 small pictures of one kind together, 2 grenades ahead: port/disk9_ahead.h */, O_disk9_quiet /* 1 no d:\\stabbed.txt, 2 lines of the log to the disk only while the game reads nothing */, O_sharp10 /* HUD at 540 and 720 lines: 1 meters with a smooth shape, 2 pictures redrawn at the size of the screen, 4 letters too: port/sharp10_quad.h */, O_small12 /* texture memory full: load a texture without its finest levels: port/small12.h */, O_around_early /* a level that is not in the cache is copied behind the menu: 1 from the choice of the level on, 2 while the menu fades out: main_copy_early */, O_places /* levels of the campaign are kept in D:\\cache: port/places.h */, NUMBER_OF_PORT_OPTIONS };
#ifndef COLL7
#define COLL7 port_opt[O_coll7]
#endif
#define PORT_TIGHT(o) (port_tight ? port_opt[o] : 0)
#ifdef __cplusplus
extern "C" {
#endif
extern int port_opt[256]; extern int port_tight;
void port_stamp(int phase);
/* pace6: what makes the game stop for a moment. port_pace6_note(kind, PACE6_NOW(), bytes) after it: a line in port_pace6[] if it took more than 3 ms */
enum { PACE6_SAVE = 1, PACE6_WAIT, PACE6_BEHIND, PACE6_LOAD, PACE6_TEXTURE, PACE6_TEXTURE_FREE, PACE6_SOUND, PACE6_CHIP_LEAD, PACE6_CHIP_IDLE, PACE6_LOGLINE, PACE6_ERRORFILE, PACE6_BSP, PACE6_PRESENT, PACE6_BETWEEN, PACE6_READ, PACE6_CORE, PACE6_PICTURE /* longer than 25 ms; bytes: the longest phase << 24 | its us */,
	DISK9_SECTION /* a part of the level's section */, DISK9_STABBED /* d:\\stabbed.txt */, DISK9_SLOW /* a read nobody waited for, asked to done */, DISK9_FULL /* no free place in the list of reads */, DISK9_FILM /* a film opened */ };
void port_pace6_note(int kind, unsigned start, unsigned bytes); void port_wait_note(int kind, unsigned start, unsigned bytes, unsigned what); void port_disk9_note(int kind, unsigned start, unsigned bytes, unsigned what); int port_pace6_save(void *file, void *state, unsigned size); void port_pace6_finish(void); void port_pace6_end_all(void); void port_pace6_rest(void); int port_pace6_line(char const *text, int size);
extern volatile int port_pace6_busy; extern int port_pace6_lost, port_pace6_keep, port_pace6_direct;
static __inline unsigned PACE6_NOW(void) { unsigned a; __asm__ volatile("rdtsc" : "=a"(a) : : "edx"); return a; }
void port_frame_end(void);
void port_xdk_forget(void);          /* xdk_fast.c: nothing is known about the state of the chip any more */
void port_xdk_forget_textures(void);
void port_phase(int phase);          /* hd.h: sets the shading rate */
enum { S_size, S_shape, S_fps, S_smooth, S_detail, S_smoke, S_clock, S_trial, S_film /* the intro film: 0 the original, 1 widescreen, 2 with 60 pictures a second */, PORT_SETTINGS };	/* settings.c, the player's display settings */
#ifdef __cplusplus
extern "C" {
#endif
extern int port_refresh; void port_refresh_measure(long count);	/* prof.c: how often a second the screen really takes a picture, 60 or 30 */
extern int port_set[PORT_SETTINGS], port_running[2], port_out_w, port_out_h, port_screen_w, port_side; extern float port_wide;
extern int port_hd; int port_size_shown(void);
int port_mode_wide(unsigned long caps, int w, int h); void port_settings_load(void); void port_settings_save(void); void port_settings_apply(void); int port_auto(void); void port_settings_restart(void); int port_settings_restart_needed(void); void port_settings_proven(void);
#ifdef __cplusplus
}
#endif
extern int port_step;                /* DYNAMIC DETAIL: 0 full detail, 1 the usual phases in blocks, 2 and 3 more */
extern int port_level;               /* how much more is shaded coarsely to stay in time: 0 nothing */
extern unsigned port_mip_blend;      /* one bit per texture stage: blend its mipmaps in this phase */
extern int port_block;               /* now shading once per 2x2 pixels */
void port_block_end(void);
void port_holes(int on);             /* the next part of the level has holes in its picture: not in blocks */
#define PORT_FAR (port_opt[O_look] & 2 ? 16777213.f / 16777215.f : 1.f)      /* the depth of the end of the view; the sky is at 1 */
int port_overlay_line(int line, char *text, int size);
#ifdef __cplusplus
}
#endif
extern int port_model_begin(char const *name, float pixels, int flags); extern void port_model_part(int kind, int triangles, int vertices);
extern void port_sky_depth(int on); extern void port_sky_late(void);
extern int port_full_window(void);
extern int port_sky_now;
extern unsigned long port_puff;		/* render_sprite.c, thin smoke: which particle is being drawn, 0: not one of render_particles.c */
extern void port_unset_vector(float *v);   /* a variable the original game never sets: cleared in the benchmark, left as it is in play */
#define SOUND8_BIG (port_opt[O_sound8_big] ? port_opt[O_sound8_big] : port_sound_cache_bytes < 0x400000 ? 32 : 0)		/* only where the sound cache is smaller than the game knows it */
#define SOUND8_WAIT (port_opt[O_sound8_wait] ? port_opt[O_sound8_wait] : port_sound_cache_bytes < 0x400000 ? 60 : 0)
extern long port_sound_cache_bytes;
#ifndef P8_ON
#define P8_ON __builtin_expect(port_opt[O_probe8], 0)
#endif
#ifndef CHIP7_ON
#define CHIP7_ON port_opt[O_chip7_hidden]	/* the offline check sets it to 1 */
#endif
