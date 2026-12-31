#pragma once
#include "port/system/processor.h"
/* phases of a frame. Tools read the names of both lists from this file: no other name with P_ or O_ and no closing brace in the comments */
enum port_phase {
	P_loop,
	P_simulate,
	P_camera,
	P_render_setup,
	P_visibility,
	P_sky,
	P_weapon_lights_setup,
	P_objects,
	P_lightmaps,
	P_shadows,
	P_lights_diffuse,
	P_decals,
	P_diffuse_textures,
	P_decals2,
	P_lights_specular,
	P_specular_lightmaps,
	P_reflection_masks,
	P_reflections,
	P_glass,
	P_fog,
	P_particles,
	P_transparent,
	P_detail_objects,
	P_fog_screen,
	P_lens_flares,
	P_hud,
	P_menus_movies,
	P_end_window,
	P_scale,
	P_overlay,
	P_wait,
	P_present,
	NUMBER_OF_PORT_PHASES
};
/* switches, most of them for any moment of the game: docs/options.md. The numbers are in use by tools and saved runs: new ones at the end,
   and what is gone keeps its place as unused */
enum port_option {
	O_frame_counter,
	O_gpu_timing,
	O_hard_mipmaps,
	O_test_point_filter,
	O_test_no_blending,
	O_test_depth_always,
	O_test_mipmap_bias,
	O_test_depth_tile,
	O_test_color_tile,
	O_test_no_textures,
	O_test_no_stencil,
	O_test_one_combiner,
	O_block_phases,
	O_block_depth_bias,
	O_draw_60,
	O_present_early,
	O_no_color_clear,
	O_skip_empty_maps,
	O_block_sharpness,
	O_dynamic_detail,
	O_merged_reflection_masks,
	O_effect_alpha_cut,
	O_present_at_once,
	O_test_profiler,
	O_test_models,
	O_sky_last,
	O_shadow_least_pixels,
	O_large_pages,
	O_test_cpu_events,
	O_gpu_clock,
	O_fan_speed,
	O_test_fixed_step,
	O_test_player,
	O_test_benchmark,
	O_test_saved_state,
	O_test_effect_groups,
	O_trimmed_sprites,
	O_short_vertex_programs,
	O_unused_surf,
	O_same_part_state,
	O_unused_pose,
	O_corner_lists,
	O_gpu_lead,
	O_unused_0,
	O_unused_1,
	O_unused_2,
	O_unused_3,
	O_unused_4,
	O_unused_5,
	O_unused_6,
	O_same_model_state,
	O_light_rectangles,
	O_short_shadow_shader,
	O_short_full_model_shader,
	O_short_lightmap_shader,
	O_short_wall_shader,
	O_test_faded_sprites,
	O_parts_out_of_view,
	O_parts_under_fog,
	O_short_model_programs,
	O_two_sides_at_once,
	O_short_shadow_programs,
	O_no_plain_detail_map,
	O_fogless_walls,
	O_merged_wall_passes,
	O_merged_unlit_masks,
	O_tight_light_rectangles,
	O_sprites_out_of_view,
	O_film_bars,
	O_test_uncovered_magenta,
	O_sprite_outlines,
	O_thin_smoke,
	O_start_nodes,
	O_surface_spheres,
	O_sound_sources_30,
	O_program_slots,
	O_test_models_off, /* 1 shadow list, 2 bones in one pass, 4 balls: off */
	O_sound_manager_30,
	O_kept_triangles,
	O_still_objects,
	O_fast_tree_walk,
	O_blended_mipmaps,
	O_block_phases_step2,
	O_block_phases_step3,
	O_unused_calmgov,
	O_block_corrections,
	O_depth_placement,
	O_shadow_placement,
	O_known_state, /* do not send again what the chip already has (port/chip/known_state.h): 1 constants, 2 viewport and program mode, 4
	                  where corners lie, 8 texture state, 16 lights, 32 textures */
	O_joined_blips, /* all marks of the motion sensor in one draw */
	O_fog_by_depth,
	O_model_strips, /* stretches of models that cannot be seen are left out. To find out what costs what: 2 the looking only, drawn as ever;
	                   3 drawn from the new lists, nothing left out */
	O_unseen_parts, /* parts of which nothing can be seen: no commands at all */
	O_unseen_dots, /* unseen_dots.h */
	O_smoke_depth, /* soft smoke plainly where nothing is near it */
	O_stall_log,
	O_background_checkpoint, /* 1 checkpoints behind the game, 3 and its time goes on */
	O_ordered_reads,
	O_background_log,
	O_light_triangles,
	O_shadow_model_detail,
	O_rider_shadow_detail,
	O_tight_from, /* from so much chip time (0.1 ms) on the savings that cost the processor something */
	O_line_of_sight,
	O_kept_sound_lines,
	O_kept_ear_filters,
	O_scene_savings, /* see port/world/scene_savings.h */
	O_program_reuse, /* program_reuse_options.h: 1 corner programs jumped to, 2 places from a table, 4 that there is no light is not sent
	                    twice */
	O_kept_ground_tree,
	O_packed_spheres,
	O_batched_particles,
	O_effect_runs, /* effect_run_options.h */
	O_particle_update, /* particle_update.h */
	O_model_sending, /* model_send_options.h: 1 constants, 2 texture state, 4 reading ahead without waiting */
	O_scenery_tail, /* scenery_tail.h */
	O_packed_sight_spheres, /* sight_line takes the spheres of packed_spheres.h */
	O_short_path_search, /* path.c: a search without a destination goes only as far as it is asked */
	O_aim_targets, /* aim_targets.h */
	O_kept_ground_answers, /* 1 the ground under bipeds that hardly move is kept (kept_ground_answers.h), 2 models' trees fetched ahead */
	O_moving_lights, /* lights of moving objects: 1 their place in the lists of the clusters (moving_relink.h), 2 where they are
	                    (moving_lamps.h) */
	O_shadow_surfaces,
	O_hidden_models, /* models wholly behind the level are not drawn: hidden_models.h */
	O_cold_pages, /* start only: port/memory/cold_pages_code.h */
	O_slim_corners, /* at a map load: port/models/slim_corners_pack.h */
	O_sound_split_size,
	O_sound_cache_size,
	O_scattered_sound_cache,
	O_sound_read_wait,
	O_idle_memory,
	O_third_buffer,
	O_two_corner_buffers,
	O_test_probe,
	O_packed_bsp, /* collision data in half the room, at a level load: port/collision/packed_bsp_nodes.h */
	O_lent_sound_cache, /* start only: port/memory/lent_sound_cache.h */
	O_texture_pieces, /* before a level loads: port/memory/texture_pieces.h */
	O_one_tile_1080, /* the two 1920x1080 buffers in one tiled area: output.h */
	O_narrow_1080, /* start only: 1920x1080 drawn so many dots wide and stretched at the end: output.h */
	O_stretch_1080, /* the stretch to 1920: 1..99 upright strips, +100 without dither, +200 nearest dot (to measure) */
	O_test_stretch, /* test: so many switches more between the narrow picture and the screen in each picture; +1000 without the safe way */
	O_wait_log, /* waits over 5 ms with file and size: port/system/wait_log.h */
	O_checkpoint_room, /* a checkpoint finds room for its copies more easily: xbox_texture_cache.c */
	O_early_textures, /* 1 small pictures of one kind together, 2 grenades ahead: port/disk/early_textures.h */
	O_quiet_disk, /* 1 no d:\\stabbed.txt, 2 lines of the log to the disk only while the game reads nothing */
	O_sharp_pictures, /* HUD at 540 and 720 lines: 1 meters with a smooth shape, 2 pictures redrawn at the size of the screen, 4 letters
	                     too: port/hud/sharp_shapes_draw.h */
	O_softer_textures, /* texture memory full: 1 load a texture without its finest levels, 2 a large one gives way to what found no place: port/memory/softer_textures.h */
	O_early_level_copy, /* a level that is not in the cache is copied behind the menu: 1 from the choice of the level on, 2 while the menu
	                       fades out: main_copy_early */
	O_level_cache, /* levels of the campaign are kept in D:\\cache: port/disk/level_cache.h */
	O_cloud_layers, /* clouds of dust and smoke gathered in a small picture: port/effects/cloud_layers.h. How many pixels a point of
	                   theirs covers at least */
	O_covered_effects, /* squares of soft smoke that one triangle of the level hides are left out: port/effects/smoke_depth.h */
	O_idle_pages, /* tables that lie idle give their memory back: 1 our menus, 2 limp bodies, 4 the textures get it:
	                 port/memory/idle_pages.h */
	O_hidden_search, /* hidden_models.h: 1 every object has an entry of its own */
	O_point_starts, /* looking up where a point is starts further down in the level's tree. Bits: 1 particles, 2 single points, 4 more room
	                   for kinds of particles, 8 particle systems ask for the next one early: port/collision/point_starts.h */
	O_decal_room, /* a new decal takes the smallest free gap without asking about every decal there is: lruv_block_new */
	O_flat_rays, /* rays along the ground for ways around things, four edges at once: port/collision/flat_rays.h */
	O_lean_ground, /* the small trees of the ground under characters packed closer and made with less work:
	                  port/collision/kept_ground_tree.h */
	O_black_dots, /* added effects: dots that add nothing are dropped: port/effects/black_dots.h */
	O_contrails_out_of_view, /* trails out of the picture get no triangles: render_contrails.c */
	O_list_rings, /* the copy of a corner list that was used longest ago is tried first: port/chip/corner_lists.c */
	O_model_groups, /* models are looked up in groups, then drawn: port/models/model_groups.h */
	O_kept_view, /* the view is compared when it changes, not for each model: port_planes_choose */
	O_few_part_looks, /* the reading ahead for parts of models is left out: port_part_ahead */
	O_unread_scenery, /* scenery at rest is not read in a step: port/simulation/still_scenery.h */
	O_unit_spots, /* heads and middles of units without a search by name: port/simulation/unit_spots.h */
	O_sound_own_random, /* chance in the sound code has numbers of its own: port/sound/sound_random.h */
	O_sound_turns, /* the sound manager works in every second picture: sound_manager.c. 1 in the step's, 2 in the one after it */
	O_sound_list_turns, /* if the sound manager works in turns: the list of playing sounds too */
	O_new_sound_lines, /* walls between a new sound and the player. Bits: 1 the short test, 2 none if it is too far away */
	O_all_scenery, /* 24,576 instead of 16,384 surfaces of the level in one picture: structure_visibility.c */
	O_layer_pairs, /* the fire and the smoke of one puff drawn in one pass: port/effects/layer_pairs.h */
	O_sprite_depths, /* soft smoke: the depth is replaced only for the sprites that need it: port/effects/sprite_depths.h. How many squares more are worth a draw */
	O_fog_screen_once, /* the fog in front of the eye: walls and models drawn once instead of twice for it, the same picture: rasterizer_xbox_environment_fog.c */
	O_unread_pictures, /* pictures that change nothing are not read. Bits: 1 the white gel of a moving light, 2 the level bump map of a wall in such light, 4 the same in reflections: rasterizer_xbox_environment.c */
	O_flat_mirrors, /* reflections on bumpy walls: direction worked out in the corners, not in every dot. Not the same picture. 1 everywhere, more: only materials where it is off by at most so many hundredths of a step of 255: gentle_bumps.h */
	O_one_screen_1080, /* start only: 1920x1080 with one 16-bit screen buffer, copied to behind the refresh: output.h */
	O_slow_rate, /* 20 or 15: that many pictures per second as the target, with O_draw_60 = 0. 0: 30 */
	O_test_pads, /* test: bits 0 to 3 controllers that are only pretended, bits 4 to 7 who gets the first one's buttons: input_xbox.c */
	O_window_savings, /* split screen: 1 the windows share a buffer of corners without a wait, 8 sky last, 16 alpha not cleared at its end, 32 rectangles of lights; 2 groups before the fog, 4 kept triangle lists, for each
	                     window */
	O_texture_room, /* 1080 lines, more room for textures. Bits: 1 what the level's section leaves free (texture_pieces_code.h), 2 the ends of the picture's rows (start only, port/display/row_ends.h) */
	O_calm_textures, /* 1080 lines: textures in use are never pushed out by new ones, large ones lose their finest level instead: port/memory/calm_textures.h. KB kept free of what is in use, 0: off */
	O_early_copy_1080, /* 1920x1080 with one screen buffer: the final copy may begin so many tenths of a ms before the refresh: port/display/early_copy.h */
	O_second_screen_1080, /* 1920x1080: a second screen buffer from the textures' memory, no waiting for the refresh. 2 shown one line higher: port/display/second_screen.h */
	O_steps_per_picture, /* 1920x1080: up to so many steps of the game in a slow picture instead of 2. Not as the original: port/system/slow_turns.h */
	O_effect_sizes_1080, /* 1080 lines: clouds of dust are gathered by the chip time of squares four times as large: cloud_layers.h */
	O_screen_copy_1080, /* the copy to the one screen buffer. Bits: 1 nearest point (it is 1 to 1), 2 in blocks of 64 dots, 4 in blocks of 128 (both from the top down: output.h) */
	O_depth_banks_1080, /* 1080 lines: 1 depth always two memory banks away from colour, 2 only moved, 3 the same bank (to see what banks are worth): buffer_placement.h */
	O_late_clear, /* the colour is not cleared before the walls: only the gaps they leave are filled after them: rasterizer_xbox.c */
	O_flashlight_walls, /* the player's own flashlight is only drawn on walls that it reaches, not on all that are in view. 1 its light, 2 its highlights: light_triangles.h */
	O_model_order, /* near models are drawn before far ones, so that the chip does not work out what they hide: render_objects.c */
	O_wall_order, /* the first pass over the walls: near materials before far ones, so that fewer dots are painted twice. 1 by their nearest triangle: structure_render.c, 2 by how far they are on the whole: port/world/wall_order_mean.h */
	O_scope_blur, /* the blur around a scope. 1 split screen: darkened in place, 2 above 540 lines worked out smaller, 4 below too: port/effects/scope_blur.h */
	O_far_mirrors, /* reflections on bumpy walls: further away the chip reads smaller detail levels of the bump map, and those are flatter. From where the quick way (flat_mirrors) is off by at most so many hundredths of a step of 255, it is used there. Not the same picture; 520 is meant: far_mirrors.h */
	O_plain_mirrors, /* the same limit for a way that is quicker still: the bumps no longer turn the direction, only the brightness. For bump maps that are as good as flat; 600 is meant. By itself for whole materials only, with far_mirrors also from some distance on. Not the same picture: far_mirrors.h */
	O_lean_mirrors, /* the reflections that stay as they were: how far a dot faces the view comes from the corners, not from one more picture. The direction is the same. Not the same to the last step: lean_mirror_program.h */
	O_light_curve, /* moving lights on walls read fewer pictures. Bits: 1 the fading is worked out (NOT identical), 2 highlights without a level bump map: port/world/light_curve.h */
	O_light_lists, /* which surfaces a moving light reaches, found with little work for the processor. 1 light, 2 highlights: port/world/light_lists.h */
	O_snow_pieces, /* squares of falling snow are drawn as a few small rectangles around the flakes: port/effects/sparse_sprites.h. How many dots a rectangle more has to save */
	O_crowd_ground, /* the ground under characters with room for 64 of them, and never made only to be thrown out in the next step: port/collision/crowd_ground.h */
	O_near_briefs, /* the objects of a room once more in few bytes, to find the few that are near: port/collision/near_briefs.h */
	O_script_sweep, /* the sweep over the script nodes of the level, every 16th step, only if one was made since the last: hs.c */
	O_late_poses, /* the bones an object had before the step are not copied for all of them before it, but when the step writes over them: interpolation.h */
	O_crowd_lights, /* room for 384 lights on moving objects instead of 160, and none that is still used is thrown out: moving_relink.h */
	O_limp_packs, /* what a falling body can touch is tested four at a time: port/collision/limp_packs.h */
	O_many_bodies, /* the update of objects in a step with many characters. 1 the order of the bones is kept for every model in use (port/simulation/object_bones.h: before, two models could throw each other out
	                  again and again), 2 definitions are fetched ahead, 4 the next unit is fetched a line at a time (port/simulation/object_ahead.h), 8 where the head is, is kept for every kind of unit (port/simulation/unit_spots.h), 16 two objects are fetched ahead, not four,
	                  32 characters and projectiles that moved are put back on the map in place (port/simulation/object_relink.h), 64 the search for free entries on the way is not repeated (port/simulation/moving_relink.h) */
	O_smoke_at_eye, /* smoke that the player stands in: puffs at the eye count for smoke_depth.h and cloud_layers.h too, so that they are not drawn with the depth replaced: render_sprite.c. 1: the same picture, except that cloud_layers.h may find its work a few pictures earlier, 2: gathered too, by the rules of cloud_layers.h and as exact as that */
	O_short_tint, /* shield sparks and other effects whose colour turns white in the middle: two stages of the pixel program instead of four. Off by a few steps of 255 where many lie over each other: port/effects/short_tint.h */
	O_black_corners, /* sparks and flashes that are added to the scene: the black border of their picture is cut off, as trimmed_sprites does with the empty border of smoke: render_sprite.c */
	O_sight_bundle, /* does a character see the player: the four lines by one walk where all are free: port/simulation/sight_bundle.h */
	O_sight_briefs, /* lines of sight use the briefs of O_near_briefs (needs it), and pass over rooms' groups in which nothing can stop them: port/simulation/line_of_sight.h */
	O_lazy_positions, /* where to go to fight: the way to a place is only searched while that place can still be the best one: port/simulation/lazy_firing_positions.h */
	O_quick_lists, /* the lists of light_lists in half the room and with less waiting for memory: port/world/quick_lists.h */
	O_shadow_boxes, /* the surfaces near small shadows from boxes that all shadows share; needs quick_lists: port/world/shadow_boxes.h */
	O_long_lists, /* long lists of corner numbers stay in the processor's second cache for the next pass over the walls: d3d_fast.c */
	O_calm_wall_order, /* wall_order 2 looks at a material again only when the view has changed, or after so many times 8 pictures (a power of two): wall_order_mean.h */
	O_light_parts, /* moving lights: a rectangle for each material with large surfaces, and those the light does not reach leave the list. 1 on, 2 (with 1) also the place of highlights on flat walls, 4 instead of 2: on bumpy walls too, NOT identical: port/world/light_parts.h */
	NUMBER_OF_PORT_OPTIONS
};
/* pictures lie between two steps of the game: at 60, and at 20, where every second one falls halfway */
#define PORT_BETWEEN (port_opt[O_draw_60] || port_opt[O_slow_rate] == 20)
#define PORT_TARGET (port_opt[O_draw_60] ? 60 : port_opt[O_slow_rate] ? port_opt[O_slow_rate] : 30)
#ifndef KEPT_GROUND
#define KEPT_GROUND port_opt[O_kept_ground_answers]
#endif
#define PORT_TIGHT(o) (port_tight ? port_opt[o] : 0)
#ifdef __cplusplus
extern "C" {
#endif
extern int port_opt[256];
extern int port_tight;
void port_stamp(int phase);
/* what makes the game stop for a moment. port_stall_note(kind, STALL_NOW(), bytes) after it: a line in port_stall[] if it took
   more than 3 ms */
enum {
	STALL_SAVE = 1,
	STALL_WAIT,
	STALL_BEHIND,
	STALL_LOAD,
	STALL_TEXTURE,
	STALL_TEXTURE_FREE,
	STALL_SOUND,
	STALL_CHIP_LEAD,
	STALL_CHIP_IDLE,
	STALL_LOGLINE,
	STALL_ERRORFILE,
	STALL_BSP,
	STALL_PRESENT,
	STALL_BETWEEN,
	STALL_READ,
	STALL_CORE,
	STALL_PICTURE, /* longer than 25 ms; bytes: the longest phase << 24 | its us */
	WAIT_LOG_SECTION, /* a part of the level's section */
	WAIT_LOG_STABBED, /* d:\\stabbed.txt */
	WAIT_LOG_SLOW, /* a read nobody waited for: from asking to done */
	WAIT_LOG_FULL, /* no free place in the list of reads */
	WAIT_LOG_FILM /* a film opened */
};
void port_stall_note(int kind, unsigned start, unsigned bytes);
void port_wait_note(int kind, unsigned start, unsigned bytes, unsigned what);
void port_wait_log_note(int kind, unsigned start, unsigned bytes, unsigned what);
int port_stall_save(void *file, void *state, unsigned size);
void port_stall_finish(void);
void port_stall_end_all(void);
void port_stall_rest(void);
int port_stall_line(char const *text, int size);
extern volatile int port_stall_busy;
extern int port_stall_lost, port_stall_keep, port_stall_direct;
/* the log, docs/log.md. port_log("map copy: ...") for words, port_event for values */
void port_log(char const *, ...);
void port_event(char level, char const *name, char const *msg, char const *f, ...);
/* how the pictures of the last minute came, in the log */
extern struct port_picture_pace {
	unsigned long pictures, over[3] /* longer than 20, 40, 100 ms */, worst /* us */, reset;
} port_picture_pace;
#define STALL_NOW processor_clock
void port_frame_end(void);
void port_xdk_forget(void); /* d3d_fast.c: nothing is known about the state of the chip any more */
void port_xdk_forget_textures(void);
void port_phase(int phase); /* output.h: sets the shading rate */
enum {
	S_size,
	S_shape,
	S_fps,
	S_smooth,
	S_detail,
	S_smoke,
	S_clock,
	S_trial,
	S_film, /* the intro film: 0 the original, 1 enhanced */
	S_fov, /* how wide the view is: 0 the original 70, then 80, 90, 100, 50, 60 */
	PORT_SETTINGS
}; /* display_settings.c, the player's display settings */
#ifdef __cplusplus
extern "C" {
#endif
extern int port_refresh;
extern int port_mhz; /* frame.c: clocks of the processor in a microsecond */
void port_refresh_measure(long count); /* frame.c: how often a second the screen really takes a picture, 60 or 30 */
extern int port_set[PORT_SETTINGS], port_running[2], port_out_w, port_out_h, port_screen_w, port_side;
extern float port_wide;
extern float port_view_wider; /* the player's field of view: how many times wider the picture's half is than at 70 */
#define PORT_VIEW(angle) (port_view_wider == 1.f ? (angle) : 2.f * arctangent(tangent((angle) * .5f) * port_view_wider, 1.f))
extern float port_letter_lean, port_letter_base, port_letter_shift; /* the next letters: how much they lean, from which line, and how far to the right */
extern int port_hd;
int port_size_shown(void);
int port_mode_wide(unsigned long caps, int w, int h);
void port_mode_shape(unsigned long caps, int w, int h);
void port_settings_load(void);
void port_settings_save(void);
void port_settings_apply(void);
int port_auto(void);
void port_settings_restart(void);
int port_settings_restart_needed(void);
void port_settings_proven(void);
#ifdef __cplusplus
}
#endif
extern int port_step; /* DYNAMIC DETAIL: 0 full detail, 1 the usual phases in blocks, 2 and 3 more */
extern int port_level; /* how much more is shaded coarsely to stay in time: 0 nothing */
extern unsigned port_mip_blend; /* one bit per texture stage: blend its mipmaps in this phase */
extern int port_block; /* now shading once per 2x2 pixels */
void port_block_end(void);
void port_holes(int on); /* the next part of the level has holes in its picture: not in blocks */
/* the depth of the end of the view; the sky is at 1 */
#define PORT_FAR (port_opt[O_block_corrections] & 2 ? 16777213.f / 16777215.f : 1.f)
int port_overlay_line(int line, char *text, int size);
#ifdef __cplusplus
}
#endif
extern int port_model_begin(char const *name, float pixels, int flags);
extern void port_model_part(int kind, int triangles, int vertices);
extern void port_sky_depth(int on);
extern void port_sky_late(void);
extern int port_full_window(void), port_player_window(void);
extern int port_sky_now;
extern unsigned long port_puff; /* render_sprite.c, thin smoke: which particle is being drawn, 0: not one of render_particles.c */
extern void port_unset_vector(float *v); /* a variable the original game never sets: cleared in the benchmark, left as it is in play */
/* only where the sound cache is smaller than the game knows it */
#define SOUND_PAGES_BIG (port_opt[O_sound_split_size] ? port_opt[O_sound_split_size] : port_sound_cache_bytes < 0x400000 ? 32 : 0)
#define SOUND_PAGES_WAIT (port_opt[O_sound_read_wait] ? port_opt[O_sound_read_wait] : port_sound_cache_bytes < 0x400000 ? 60 : 0)
extern long port_sound_cache_bytes;
extern int port_view_changed; /* counts: global_window_parameters is new */
#ifndef COLD_ON
#define COLD_ON __builtin_expect(port_opt[O_test_probe], 0)
#endif
#define PORT_AHEAD 2 /* for load of _texture_cache_bitmap_get_hardware_format: asked for, but not drawn in this picture (calm_textures.h) */
#define WINDOW_SAVING(bit) (port_opt[O_window_savings] & (bit))
#ifndef HIDDEN_ON
#define HIDDEN_ON port_opt[O_hidden_models] /* the offline check sets it to 1 */
#endif
