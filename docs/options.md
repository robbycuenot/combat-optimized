# Options

An option is a number in the table `port_opt`. The names are in `port/system/port.h`, the defaults in `port/system/frame.c`; an option without an entry there is 0. In the code an option is read as `port_opt[O_name]`.

- **Players** cannot set options. They have the settings in the menu, see [display.md](display.md#1-settings).
- **The test build** can change them over the debug link while the game runs, see [testing.md](testing.md#the-debug-link).
- "Bits" or "sum" means that several numbers can be added.
- "Start only" means that a change while the game runs does nothing. "At a map load" means that it acts for the next level.
- A few options act only while the chip is short of time, see [Options in world drawing](world-drawing.md#options).

## Set by the player

The display settings set these when the game starts and when the player changes them. The default is what the program begins with before that.

| Option | Default | Meaning |
|---|---|---|
| `O_frame_counter` | 1 | 0 off, 1 counter, 2 more lines (test build); set by FRAME COUNTER, for players 0 |
| `O_block_phases` | 0 | phases always shaded once per 2x2 dots; set by DETAIL |
| `O_draw_60` | 1 | 60 pictures per second as the target |
| `O_slow_rate` | 0 | 20 or 15: that target instead of 30, when `O_draw_60` is 0. At 20, objects are drawn between two steps as at 60 |
| `O_dynamic_detail` | 0 | coarser shading when a picture would be late |
| `O_gpu_clock` | 32 | multiplier of the chip's clock: 28 is 233 MHz, 32 is 266. The settings set it at the start, for players to 28 |
| `O_thin_smoke` | 0 | 2 always fewer smoke sprites, set by SMOKE |

## Always on for players

Nobody needs to change these. Set to 0 in a test build they show the old way, for comparing.

| Option | Default | Meaning |
|---|---|---|
| `O_hard_mipmaps` | 1 | no blending between mipmaps where it cannot be seen; 2 no mipmaps (test) |
| `O_block_depth_bias` | 4 | depth correction for phases shaded in blocks |
| `O_present_early` | 1 | refreshes a picture may start earlier at 60 |
| `O_no_color_clear` | 1 | colour is not cleared where the sky fills it |
| `O_skip_empty_maps` | 1 | missing maps are replaced by a constant |
| `O_block_sharpness` | 4 | sharper mipmap in blocks, in quarters |
| `O_merged_reflection_masks` | 1 | reflection mask drawn with the lightmap pass |
| `O_effect_alpha_cut` | 1 | dots of effects that cannot be seen are dropped; the value less 1 is the limit |
| `O_present_at_once` | 1 | 1 only the benchmark shows late pictures at once, 2 always |
| `O_sky_last` | 1 | sky drawn after the level |
| `O_shadow_least_pixels` | 30 | smallest object that throws a shadow, in dots |
| `O_trimmed_sprites` | 1 | empty edges of sprites are not drawn |
| `O_short_vertex_programs` | 2 | 1 shorter programs, 2 also for parts with one bone |
| `O_same_part_state` | 1 | state of a model part not set again for the next one |
| `O_corner_lists` | 1 | kept corner lists; 2 checks them (test) |
| `O_gpu_lead` | 1 | pictures the processor may be ahead of the chip |
| `O_same_model_state` | 1 | the state of one model is not set again for the next one |
| `O_light_rectangles` | 1 | lights and shadows only inside their rectangle |
| `O_short_shadow_shader` | 1 | shadow shader in two steps instead of four |
| `O_parts_out_of_view` | 1 | model parts beyond a side of the picture are left out |
| `O_parts_under_fog` | 1 | parts wholly outside the fog use the program without fog (small differences, see [world-drawing.md](world-drawing.md#shorter-corner-programs)) |
| `O_short_model_programs` | 1 | vertex programs for parts without reflection, lights or detail |
| `O_two_sides_at_once` | 1 | two-sided parts in one draw |
| `O_short_shadow_programs` | 1 | short vertex programs for shadows |
| `O_no_plain_detail_map` | 1 | the default detail map is left out: one colour all over |
| `O_fogless_walls` | 1 | no fog pass where no fog can be |
| `O_tight_light_rectangles` | 1 | tighter rectangle above 540 lines; 2 slices |
| `O_sprites_out_of_view` | 1 | sprites that cannot be seen are left out |
| `O_film_bars` | 1 | nothing drawn under the black bars of film scenes |
| `O_start_nodes` | 1 | collision walks start deeper in the tree |
| `O_surface_spheres` | 1 | spheres around level surfaces |
| `O_program_slots` | 1 | several vertex programs stay on the chip |
| `O_kept_triangles` | 1 | triangle lists kept between pictures |
| `O_still_objects` | 7 | bits: bones on demand, still scenery, swaying trees |
| `O_fast_tree_walk` | 1 | faster collision walks, boxes, cluster table |
| `O_blended_mipmaps` | 15 | phases that still blend mipmaps, one bit each |
| `O_block_phases_step2` | 0x13ff9 | phases in blocks at the second step of dynamic detail |
| `O_block_phases_step3` | 0x13ff9 | at the third step |
| `O_block_corrections` | 3 | 1 parts with holes not in blocks, 2 far depth before the sky |
| `O_known_state` | 31 | bits: constants, viewport, places, texture state, lights; 32 textures (off) |
| `O_fog_by_depth` | 1 | fog pass limited by depth; 2 the older way (test) |
| `O_unseen_dots` | 127 | bits: 1 empty dots of HUD pictures, 2 only their visible box, 4 empty dots of sky layers, 8 full sky layers not blended, 16 decals out of view, 32 empty dots of reflection masks, 64 faded lens flares |
| `O_smoke_depth` | 1 | soft smoke drawn plainly where nothing is near |
| `O_background_checkpoint` | 3 | 1 checkpoint written behind the game, 3 and its time goes on |
| `O_background_log` | 1 | log lines written behind the game |
| `O_light_triangles` | 3 | sum: 1 on, 2 grazing light left out (one step of 255 may differ), 4 slices |
| `O_shadow_model_detail` | 20 | 16 and 4 together; how fine models are drawn for shadows |
| `O_tight_from` | 165 | chip time in 0.1 ms from which savings that cost processor time are used |
| `O_line_of_sight` | 1 | faster sight lines |
| `O_kept_sound_lines` | 1 | answers kept for sounds |
| `O_kept_ear_filters` | 1 | direction filters sent only when changed |
| `O_scene_savings` | 15 | bits: 1 clusters not visited again, 2 groups of triangles before the fog, 4 openings and lists fetched ahead, 8 page directories not read whole in every picture |
| `O_window_savings` | 63 | split screen, bits: 1 the windows share a buffer of changing corners without a wait for the chip, 2 groups of triangles before the fog and 4 triangle lists are kept for each window, 8 the sky is drawn after the walls, 16 the alpha is not cleared at the end of a window, 32 lights and shadows only inside their rectangle |
| `O_program_reuse` | 7 | 1 programs jumped to, 2 places from a table, 4 no light sent once |
| `O_kept_ground_tree` | 1 | ground around bipeds kept |
| `O_packed_spheres` | 1 | objects' spheres packed by cluster |
| `O_near_briefs` | 0 | the packed spheres once more in few bytes, to pass over those far away. Needs `O_packed_spheres`. Not tried on a console yet |
| `O_batched_particles` | 1 | particles of a kind in one go |
| `O_effect_runs` | 1 | effects after effects share state |
| `O_particle_update` | 1 | faster moving of particles |
| `O_model_sending` | 7 | 1 constants, 2 texture state, 4 reading ahead without waiting |
| `O_scenery_tail` | 1 | soldiers skip plain scenery |
| `O_packed_sight_spheres` | 1 | sight lines use the packed spheres |
| `O_sight_bundle` | 0 | does a character see the player: four lines answered by one walk |
| `O_sight_briefs` | 0 | lines of sight use the briefs of `O_near_briefs` (needs it) and pass over groups that cannot stop them |
| `O_lazy_positions` | 0 | where to go in a fight: the way to a place is only searched while that place can still be the best |
| `O_short_path_search` | 1 | a path search without destination goes only as far as asked |
| `O_aim_targets` | 1 | faster search for aim targets |
| `O_kept_ground_answers` | 3 | 1 answers kept, 2 models' trees read ahead |
| `O_moving_lights` | 3 | 1 back into the same clusters, 2 where the light is |
| `O_shadow_surfaces` | 7 | bits: 1 surfaces near a moving shadow kept, 2 whole words of surfaces marked at once, 4 balls against four planes at a time |
| `O_hidden_models` | 1 | models behind the level are not drawn |
| `O_slim_corners` | 2 | at a map load: slim corners; 2 also leaves out models never used |
| `O_idle_memory` | 3 | start only; bits: 1 lists and matrices in the main stack, 2 statistic buffer only when needed, 4 film code unloaded (off) |
| `O_third_buffer` | 225 | start only: most pages of 16 KB it may take from textures |
| `O_two_corner_buffers` | 1 | from 720 lines on two buffers for changing corners instead of three |
| `O_packed_bsp` | 1 | at a level load: collision data in half the room |
| `O_texture_pieces` | 3 | before a level loads: free pieces of memory for textures |
| `O_quiet_disk` | 1 | sum: 1 no `stabbed.txt`, 2 the log is only written while nothing is read (off) |
| `O_sharp_pictures` | 15 | 1 meters, 2 HUD pictures, 4 letters, 8 menu pictures |
| `O_softer_textures` | 3 | when the memory is full: 1 softer textures, 2 a large one gives way to a picture of the HUD or a menu that found no room |
| `O_level_cache` | 1 | unpacked campaign levels are kept in `cache` beside the game |
| `O_late_clear` | 1 | the colour is not cleared; the gaps that walls and models leave are filled after them |
| `O_flashlight_walls` | 3 | the player's flashlight only on walls that it reaches. Bits: 1 its light, 2 its highlights |
| `O_model_order` | 1 | near models first |
| `O_wall_order` | 2 | near materials of the level first. 1 by their nearest triangle, 2 by how far they are on the whole |
| `O_scope_blur` | 3 | the blur around a scope. Bits: 1 split screen: darkened (and night vision) in place, 2 above 540 lines worked out at half and a quarter of the size, 4 up to 540 lines too (at half) |
| `O_light_lists` | 3 | lists for moving lights that cost the processor little. Bits: 1 light, 2 highlights |
| `O_script_sweep` | 0 | every 16th step: the sweep over the script nodes of the level only when one was made or freed since the last. Same game |
| `O_late_poses` | 0 | the bones an object had before the step are copied when the step writes over them, not for every object before it. Same picture |
| `O_crowd_lights` | 0 | room for 384 lights on moving objects in the table of near surfaces instead of 160; a light still in use keeps its place. Same game |
| `O_limp_packs` | 0 | what a falling body can touch is tested four at a time (17 KB of stack while it falls). Same game |
| `O_quick_lists` | 0 | the lists of `O_light_lists` in half the room and with less waiting for memory |
| `O_shadow_boxes` | 0 | surfaces near small shadows come from boxes that all shadows share; needs `O_quick_lists` |
| `O_long_lists` | 0 | long lists of corner numbers stay in the processor's second cache for the next pass over the walls |
| `O_calm_wall_order` | 0 | `O_wall_order` 2 looks at a material again only when the view has changed, or after so many times 8 pictures (a power of two; 8 to try) |
| `O_merged_unlit_masks` | 1 | the reflection mask is joined also on walls no highlight reaches |
| `O_idle_pages` | 3 | start only; bits: 1 our menus' tables only in memory while a menu can open, 2 the list for limp bodies on the stack, 4 textures get what that saves (off) |
| `O_hidden_search` | 1 | the search for hidden models has an entry of its own for each object |
| `O_point_starts` | 15 | bits: 1 particles and 2 single points start deeper in the level's tree, 4 room for more kinds of particles, 8 the next particle fetched early |
| `O_decal_room` | 1 | a new decal finds its place without asking all others |
| `O_flat_rays` | 1 | rays along the ground: four edges at once, the last answers kept |
| `O_lean_ground` | 1 | kept ground packed closer, so that it always fits |
| `O_crowd_ground` | 0 | kept ground for 64 characters instead of 32, and none made that is thrown out in the next step. Needs `O_lean_ground`. Not tried on a console yet |
| `O_black_dots` | 1 | dots of added effects that add nothing are dropped |
| `O_contrails_out_of_view` | 1 | trails out of the picture are not built |
| `O_list_rings` | 1 | the copy of a corner list used longest ago is tried first |
| `O_model_groups` | 1 | models are looked up in groups of 16, then drawn |
| `O_kept_view` | 1 | the view is compared when it changes, not for each model |
| `O_few_part_looks` | 1 | no reading ahead for parts of models |
| `O_unread_scenery` | 1 | scenery at rest is not read in each step |
| `O_unit_spots` | 1 | heads and middles of characters without a search by name |
| `O_new_sound_lines` | 3 | bits: 1 short wall test for new sounds, 2 none for sounds too far away to be heard |

## Changed by the program itself

Defaults that the program changes when it has to, for example when memory is missing, or values that only matter to our tools.

| Option | Default | Meaning |
|---|---|---|
| `O_gpu_timing` | 1 | time stamps from the chip; dynamic detail needs them; set to 0 without memory |
| `O_large_pages` | 1 | memory in 4 MB pages; switched off before a restart and by tools |
| `O_fan_speed` | 75 | least fan speed in percent while the chip is faster |
| `O_shadow_placement` | 1 | other place of the second shadow picture; set to 0 without memory |
| `O_sound_split_size` | 0 | KB from which a played piece gives up its place; 0 chooses by cache size |
| `O_sound_read_wait` | 0 | how long a sound may wait for the disk; 0 chooses by cache size |
| `O_wait_log` | 1 | keeps the last waits over 5 ms in memory; on in both builds |

## Off

In the program but not in use. Do not switch one on without testing it: some change the picture, some were only tried on a PC. See [Tried and dropped](overview.md#tried-and-dropped).

| Option | Default | Meaning |
|---|---|---|
| `O_short_full_model_shader` | 3 | shorter shader for model parts that lack something. 3 rounds as the long one, 1 does not |
| `O_short_lightmap_shader` | 0 | shorter lightmap shader for plain walls |
| `O_short_wall_shader` | 0 | shorter wall shader without a second detail map |
| `O_test_faded_sprites` | 0 | faded and empty sprites as empty boxes; `O_sprites_out_of_view` does more |
| `O_merged_wall_passes` | 0 | finds walls whose passes can be joined |
| `O_sprite_outlines` | 0 | sprites cut along their outline |
| `O_sound_sources_30` | 0 | playing sounds follow their source 30 times per second |
| `O_sound_manager_30` | 0 | sound manager 30 times per second |
| `O_depth_placement` | 0 | other place of the depth buffer in the memory banks |
| `O_joined_blips` | 0 | motion sensor marks in one draw |
| `O_model_strips` | 0 | unseen runs of models left out; 2 and 3 to measure |
| `O_unseen_parts` | 0 | parts of which nothing can be seen send no commands. **Leave it off**: it hides glowing displays and lights |
| `O_ordered_reads` | 0 | at most two reads at the disk, the awaited one first |
| `O_rider_shadow_detail` | 0 | coarser riders in a vehicle's shadow (not exact) |
| `O_cold_pages` | 0 | start only; level data out of memory, fetched again when touched |
| `O_scattered_sound_cache` | 0 | start only |
| `O_lent_sound_cache` | 0 | start only: KB the sound cache keeps of its own |
| `O_checkpoint_room` | 0 | a checkpoint finds room for its copies more easily |
| `O_early_textures` | 0 | 1 small pictures of a kind together, 2 grenades ahead |
| `O_early_level_copy` | 0 | the level chosen in the menu is copied behind the menu: 1 while the difficulty is chosen, 2 while the menu fades out |
| `O_cloud_layers` | 4 | clouds of dust and smoke gathered in a small picture: how many dots a point of theirs covers at least (0: off). Differs by up to about 10 of 255 |
| `O_sprite_depths` | 4 | soft smoke: groups cut into parts that have their depth replaced apart from each other: how many squares more are worth a draw (0: off) |
| `O_fog_screen_once` | 1 | the fog in front of the eye (swamp): walls and models drawn once for it instead of twice, the same picture |
| `O_light_curve` | 1 | moving lights on walls. Bits: 1 the fading worked out instead of read (mostly 0 or 1 step of 255 off, highlights up to 12 at worst), 2 the level bump map of a wall not read for highlights (same picture) |
| `O_unread_pictures` | 7 | pictures that change nothing are not read. Bits: 1 the white gel of a moving light without one, 2 the level bump map of a wall in such light, 4 the same in reflections |
| `O_flat_mirrors` | 520 | reflections on bumpy walls: their direction is worked out in the corners instead of in every dot. Not the same picture. 1 everywhere; more: only materials that it puts off by at most so many hundredths of a step of 255 (520 is meant) |
| `O_far_mirrors` | 0 | the same for walls that are further away, where the chip reads a smaller and flatter detail level of the bump map. The number is the same limit; 520 is meant. Not the same picture. Saves little: large triangles count as near by their nearest point |
| `O_snow_pieces` | 400 | falling snow drawn as small rectangles around the flakes, where that saves at least so many dots for each further rectangle; the empty rest of each square is left out. 0 whole squares |
| `O_plain_mirrors` | 0 | the same limit for the way flat materials are drawn: the bumps change the brightness, not the direction. For bump maps that are as good as flat; 600 is meant. Not the same picture |
| `O_light_parts` | 0 | moving lights: materials with large surfaces are cut to the light exactly and get up to eight rectangles of their own; surfaces it does not reach leave the list. At most 500 surfaces are looked at in a picture, and only where it saved enough the last time. 1 on (same picture), 3 also cuts to the place where a highlight can be, on flat walls (same picture), 5 the same on bumpy walls, by the slope that 95 of 100 dots stay under (single steep dots can lose their glint). Not tried on a console yet |
| `O_lean_mirrors` | 0 | the reflections that are still worked out in every dot do without the second picture of directions; the corners say how far a dot faces the view. The direction is the same, the brightness is not to the last step |
| `O_covered_effects` | 0 | squares of soft smoke that one triangle of the level hides are left out |
| `O_smoke_at_eye` | 0 | smoke the player stands in is not drawn with its depth replaced. 1: same picture, 2: gathered in the small picture too |
| `O_short_tint` | 0 | shield sparks in two stages of the pixel program instead of four, a few steps of 255 off |
| `O_black_corners` | 0 | the black border of sparks and flashes is cut off |
| `O_sound_turns` | 0 | the sound manager works in every second picture: 1 in the step's own, 2 in the one after it |
| `O_sound_list_turns` | 0 | with `O_sound_turns` 2: the list of playing sounds too |
| `O_sound_own_random` | 0 | chance in the sound code has random numbers of its own |
| `O_all_scenery` | 0 | up to 24,576 surfaces of the level in one picture, not 16,384 |
| `O_many_bodies` | 0 | the update of objects in a step with many characters; the same results. Bits: 1 the order of the bones is kept for every model in use, 2 definitions are fetched ahead, 4 the next character is fetched a line at a time, 8 where the head is, is kept for every kind of character, 16 two objects are fetched ahead, not four, 32 characters and projectiles are put back on the map in place, 64 the search for free entries on the way is not repeated |

## For tests

Only the test build can change these.

| Option | Default | Meaning |
|---|---|---|
| `O_test_point_filter` | 0 | nearest dot for all textures |
| `O_test_no_blending` | 0 | no blending |
| `O_test_depth_always` | 0 | depth test for equal always passes |
| `O_test_mipmap_bias` | 0 | mipmap bias in quarters |
| `O_test_depth_tile` | 0 | 0 compressed, 1 plain, 2 no depth tile |
| `O_test_color_tile` | 0 | no tile for the colour buffer |
| `O_test_no_textures` | 0 | texture stages switched off, one bit each |
| `O_test_no_stencil` | 0 | no stencil |
| `O_test_one_combiner` | 0 | one combiner stage only |
| `O_test_profiler` | 0 | where the processor is, every ms |
| `O_test_models` | 0 | list of models drawn, or only one of them |
| `O_test_cpu_events` | 0 | the processor's event counter |
| `O_test_fixed_step` | 0 | fixed time per picture |
| `O_test_player` | 0 | the benchmark player plays |
| `O_test_benchmark` | 0 | a run that is the same every time |
| `O_test_saved_state` | 0 | 1 keep, 2 load the state of the battle |
| `O_test_effect_groups` | 0 | counts groups of effects |
| `O_test_uncovered_magenta` | 0 | what the sky leaves open shows magenta |
| `O_test_models_off` | 0 | switches things off: 1 the list of what throws shadows, 2 bones in one pass, 4 balls around parts |
| `O_stall_log` | 0 | records stalls over 3 ms |
| `O_sound_cache_size` | 0 | KB, smaller sound cache |
| `O_test_probe` | 0 | watches animations, models and disk |
| `O_one_tile_1080` | 1 | 1080 only: both screen buffers in one tile |
| `O_narrow_1080` | 0 | 1080 only, start only: drawn so many dots wide, then stretched |
| `O_one_screen_1080` | 1 | 1080 only, start only: one screen buffer of 16 bits, the other's memory for textures |
| `O_texture_room` | 1 | 1080 only, more room for textures, bits: 1 what the current section leaves free of the level block, 2 the pages at the ends of the picture's rows, which are never drawn (start only) |
| `O_calm_textures` | 0 | 1080 only: KB kept free of textures in use (512 is meant). Textures in use are not pushed out, large ones lose their finest level instead. Not the same picture in views that need more than there is |
| `O_early_copy_1080` | 0 | 1080 only, one screen buffer: the final copy may begin up to so many tenths of a ms before the refresh. Not tried on a console yet |
| `O_second_screen_1080` | 1 | 1080 only: a second screen buffer from the textures' memory (4.2 MB), so the chip does not wait for the refresh. 2: both shown one line higher (a black line more at the top, not needed). Can be changed while the game runs. Given back until the level ends when textures find no room for 30 pictures in a row |
| `O_steps_per_picture` | 0 | 1080 only: up to so many steps of the game in a slow picture instead of 2 (3 to 7), so that the game keeps its speed below 15 pictures per second. **Not as the original.** Not tried on a console yet |
| `O_stretch_1080` | 0 | how the stretch is done, to measure |
| `O_effect_sizes_1080` | 0 | 1080 only: `O_cloud_layers` counts the chip time of squares four times as large, so smaller clouds are gathered too. Differs by up to about 20 of 255 |
| `O_screen_copy_1080` | 0 | 1080 only: the copy to the one screen buffer. Bits: 1 nearest point instead of a filter, 2 in blocks of 64 dots, 4 in blocks of 128. Same picture |
| `O_depth_banks_1080` | 0 | 1920x1080 only: where the depth lies beside the colour. 1 always two memory banks away, 2 only moved, 3 the same bank (to measure). Same picture |
| `O_test_stretch` | 0 | many extra switches of the target |

## Without a function

No code reads these: `O_unused_surf`, `O_unused_pose`, `O_unused_0`, `O_unused_1`, `O_unused_2`, `O_unused_3`, `O_unused_4`, `O_unused_5`, `O_unused_6`, `O_unused_calmgov`. They only keep the numbers of the others in place.
