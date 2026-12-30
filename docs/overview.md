# All fixes and optimizations

One line for each change. The last column leads to the full description.

- **Same result?** *Exact*: the picture or the state of the game is meant to be the same, and was compared with our own first build where a comparison is described. *Agreed*: different on purpose. *Nearly*: a small known difference, described in the details.
- **Gain** is given only if it was measured for this change. "–" means not measured separately. "fps" are pictures per second in one fixed battle on the level b30 ("The Silent Cartographer") with the graphics chip at 266 MHz, on earlier builds. Gains do not add up. Everything was measured on one console. All changes from 0.83.0 to 0.84.0 together: 56.95 to 58.28 fps in that battle, at 854x480 with full detail; processor time 15.40 to 14.13 ms and chip time 14.35 to 13.94 ms per picture.
- **Option** is the entry that switches the change, see [options.md](options.md). "–" means always on.
- Paths beginning with `port/` are in `src/port/`; paths beginning with `source/` are the decompiled game.

## Display

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Resolution and shape | 640x480 | 854x480, 960x540, 1280x720, in 16:9 or 4:3, every dot drawn | Agreed | – | menu | `port/display/output.h`, `port/menu/display_settings.c` | [details](display.md#2-modes) |
| 60 pictures | One picture for each of the 30 steps per second | Up to 60 pictures; objects are drawn between the last two steps, the steps stay 30 | Agreed (picture); steps unchanged | – | `O_draw_60` | `port/display/interpolation.h`, `source/main/main.c` | [details](simulation-and-timing.md#1-60-pictures-30-steps) |
| Counters per turn of the loop | Weapon exchange, automatic checkpoint and levelling of the view counted turns of the loop | They count time | Exact at 30 | 29.9 counts per second at 60 pictures, 30.0 at 30 | – | `source/game/player_control.c`, `source/main/main.c` | [details](simulation-and-timing.md#counters-per-turn-of-the-loop) |
| Clock | Took 60 refreshes per second for granted | Measures whether it is 60 or 30 | Exact at 60 | – | – | `port/system/frame.c` | [details](simulation-and-timing.md#the-clock) |
| Third screen buffer | Two buffers: a late picture waits and the chip stands still | A third one, at 720 lines taken from texture memory | Exact | 32.3 to 38.6 fps at 720 lines, with the memory savings it needs | `O_third_buffer`, `O_two_corner_buffers` | `port/display/third_buffer.h` | [details](display.md#3-showing-the-picture) |
| Rare lockup | – (seen in our program) | Line length and address of the drawing surface are sent twice after a change | Exact | 5000 pictures before a stop, 19000 without one, in a stress test | – | `port/display/output.h` | [details](world-drawing.md#1-preventing-a-rare-lockup) |
| Coarser shading | – | DETAIL: some drawing steps shaded once for 2x2 dots, when needed or always | Agreed, off by default | 26.25 to 21.06 ms of chip time in one picture (transparent things) | `O_dynamic_detail`, `O_block_phases` | `port/display/output.h`, `port/system/frame.c` | [details](world-drawing.md#2-detail-settings-shading-in-2x2-blocks) |
| Loading screen | Slept 16 ms, then waited for the screen too: 36 to 40 pictures per second | 60 pictures per second, animation at its old pace | Agreed | 1257 of 1258 pictures on time | `O_draw_60` | `source/interface/progress_bar.c` | [details](display.md#7-loading-screen) |
| Start of the loading screen | Stood still .33 to .38 s while sounds faded | The fade goes on during the loading screen | Agreed | .04 to .13 s | – | `source/sound/sound_manager.c` | [details](display.md#7-loading-screen) |
| Shadow pictures | Picture and blurred copy in the same memory bank | In different banks, 480 lines only | Exact | .02 to .06 ms of chip time | `O_shadow_placement` | `port/display/buffer_placement.h` | [details](world-drawing.md#shadow-pictures-in-faster-memory-places) |

## World drawing

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Finding what is visible | Visited the same clusters many times, tested one plane at a time | Every opening worked out once, four planes at a time | Exact | .7 % (tree walk); .3 to .4 % (an earlier part) | `O_scene_savings`, `O_fast_tree_walk` | `source/structures/structure_visibility.c`, `port/world/scene_savings.h` | [details](world-drawing.md#finding-what-is-visible) |
| Marks for surfaces | A word for each surface | A bit for each | Exact | about 500 KB of memory | – | `port/world/marked_surfaces.h` | [details](world-drawing.md#finding-what-is-visible) |
| Triangle groups | Sorted again for every pass | Once for each picture; up to 540 lines kept between pictures | Exact | – | `O_kept_triangles` | `port/world/kept_triangles.h` | [details](world-drawing.md#drawing-it) |
| Reflection mask | A pass of its own | Part of the lightmap pass | Exact | – | `O_merged_reflection_masks` | `source/rasterizer/xbox/rasterizer_xbox_environment.c` | [details](world-drawing.md#fewer-passes-and-pixels) |
| Sky | Drawn first, then painted over | Drawn after the walls | Exact | – | `O_sky_last` | `source/render/render_sky.c` | [details](world-drawing.md#fewer-passes-and-pixels) |
| Clearing | Colour always cleared | Not under a sky that covers everything | Exact | – | `O_no_color_clear` | `source/rasterizer/xbox/rasterizer_xbox.c` | [details](world-drawing.md#fewer-passes-and-pixels) |
| Film bars | Drew under the black bars | Nothing is drawn there | Exact | .8 % at 720 lines | `O_film_bars` | `port/world/light_rectangle.h` | [details](world-drawing.md#fewer-passes-and-pixels) |
| Fog on walls | A pass over every visible wall | Only where fog can be | Exact | .26 ms of chip time (`O_fog_by_depth`) | `O_fog_by_depth`, `O_fogless_walls` | `port/world/fog_pass.h` | [details](world-drawing.md#fog-on-the-level) |
| Lights and shadows | Whole triangles, most pixels rejected | Only inside the rectangle they can reach | Exact | 2.0 % at 720 lines | `O_light_rectangles`, `O_tight_light_rectangles` | `port/world/light_rectangle.h` | [details](world-drawing.md#drawing-only-inside-a-rectangle) |
| Surfaces for a light | All surfaces near it | Only those it reaches | Nearly: one step of 255 for grazing light | – | `O_light_triangles` | `port/world/light_triangles.h`, `port/world/light_shape.h` | [details](world-drawing.md#leaving-out-surfaces-and-shadows) |
| Models in shadow pictures | As fine as in the picture | Coarser where the shadow picture cannot show it | Nearly | – | `O_shadow_model_detail` | `source/render/render_objects.c` | [details](world-drawing.md#leaving-out-surfaces-and-shadows) |
| Surfaces near a moving shadow | Looked for in every picture | Kept while the object stays near | Exact | – | `O_shadow_surfaces` | `port/world/shadow_surfaces.h` | [details](world-drawing.md#shorter-lists) |
| Shadow shader | Four shading steps | Two | Exact | 1.2 % at 720 lines | `O_short_shadow_shader` | `source/rasterizer/xbox/rasterizer_xbox_shadows.c` | [details](world-drawing.md#smaller-shadow-program) |
| Lens flares | Waited for the chip's answer; 262 KB table | Answer read a picture later; 16 KB | Nearly: visibility one picture older | – | – | `source/rasterizer/rasterizer_lights.c` | [details](world-drawing.md#lens-flares) |
| Dots that change nothing | Empty dots of sky, effects, masks and flares blended | Dropped early | Exact | – | `O_unseen_dots`, `O_effect_alpha_cut` | `port/world/unseen_dots.h` | [details](world-drawing.md#9-small-things) |
| Missing wall maps | A texture of one colour is read | The colour itself is used | Exact | – | `O_skip_empty_maps` | `source/rasterizer/xbox/rasterizer_xbox_environment.c` | [details](world-drawing.md#9-small-things) |
| Detail levels in the lightmap pass | Two levels of each texture blended | One level for two of the four textures | Nearly: not measured | – | `O_hard_mipmaps`, `O_blended_mipmaps` | `source/rasterizer/xbox/rasterizer_xbox.h` | [details](world-drawing.md#9-small-things) |

## Models

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Corner programs | A few general ones | Shorter ones for what a part needs | Exact, but nearly for `O_parts_under_fog` | 5.2 % at 720 lines (first set) | `O_short_vertex_programs`, `O_short_model_programs`, `O_short_shadow_programs`, `O_parts_under_fog`, `O_no_plain_detail_map` | `port/chip/short_vertex_programs.h` | [details](world-drawing.md#shorter-corner-programs) |
| Two-sided parts | Drawn twice | Once, where the lighting allows it | Exact | 1.3 % at 720 lines | `O_two_sides_at_once` | `source/rasterizer/xbox/rasterizer_xbox_models.c` | [details](world-drawing.md#shorter-corner-programs) |
| State of parts | Sent again for each part | Only what differs | Exact | 7.2 to 6.0 ms of processor time for objects, 720 lines | `O_same_part_state`, `O_same_model_state` | `source/rasterizer/xbox/rasterizer_xbox_models.c` | [details](world-drawing.md#sending-only-what-changes) |
| Parts outside the view | Whole objects tested | Parts tested too | Exact | 2.5 % at 720 lines | `O_parts_out_of_view` | `port/models/part_spheres.h` | [details](world-drawing.md#leaving-out-parts-outside-the-view) |
| Hidden models | Drawn behind walls | Left out when the level proves them hidden | Exact, with one [risk](#known-limits) | .4 ms of chip time | `O_hidden_models`, `O_hidden_search` | `port/models/hidden_models.h` | [details](world-drawing.md#leaving-out-hidden-models) |
| Corner lists | Copied into the command list every time | Kept, and the chip jumps there | Exact | 41.1 to 42.1 fps at 480 lines, 35.3 to 36.0 at 720 | `O_corner_lists` | `port/chip/corner_lists.c` | [details](world-drawing.md#kept-lists-and-tables) |
| Corner programs in memory | Copied each time | Kept up to 540 lines | Exact | – | `O_program_reuse`, `O_program_slots` | `port/chip/kept_programs.h` | [details](world-drawing.md#kept-lists-and-tables) |
| Material and bone tables | Worked out again | Kept for the loaded map | Exact | .8 % at 480 lines (first tables) | `O_model_sending` | `port/models/part_look.h`, `port/models/bone_constants.h` | [details](world-drawing.md#kept-lists-and-tables) |
| Models one after another | Each looked up, then drawn | Looked up in groups of 16, then drawn in the same order | Exact | – | `O_model_groups`, `O_kept_view`, `O_list_rings`, `O_few_part_looks` | `port/models/model_groups.h` | [details](world-drawing.md#kept-lists-and-tables) |

## Effects

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Soft smoke | Replaces its depth for every pixel | Drawn plainly where nothing is near | Exact | 43.4 to 33.8 ms of chip time in the heaviest of three frozen moments | `O_smoke_depth` | `port/effects/smoke_depth.h` | [details](world-drawing.md#smoke-that-replaces-its-depth) |
| Sprites | Whole squares | Only the visible box, none out of view | Nearly: fog on dust 2 to 4 of 255 | 2.2 % and .5 % at 720 lines | `O_trimmed_sprites`, `O_sprites_out_of_view` | `source/render/render_sprite.c` | [details](world-drawing.md#trimmed-squares) |
| Building particles | One by one | In batches | Exact | – | `O_batched_particles` | `port/effects/batched_particles.h` | [details](world-drawing.md#building-particles-in-batches) |
| Effects in a row | All state for each | Only what differs | Exact | – | `O_effect_runs` | `port/effects/effect_runs.h` | [details](world-drawing.md#effect-groups-that-follow-each-other) |
| Dots that add nothing | Read, added to and written back | Dropped | Exact | 2.6 ms of chip time in the dust of a grenade | `O_black_dots` | `port/effects/black_dots.h` | [details](world-drawing.md#dots-that-add-nothing) |
| Trails out of the picture | Built and sent | Not built | Exact | – | `O_contrails_out_of_view` | `source/render/render_contrails.c` | [details](world-drawing.md#trails-out-of-the-picture) |
| New decals | All others asked for their place | The smallest gap taken at once | Exact | – | `O_decal_room` | `source/memory/lruv_cache.c` | – |
| Moving particles | Collision test for each | Skipped where nothing can be hit | Exact | .2 % at 480 lines (an earlier set) | `O_particle_update` | `port/effects/particle_update.h`, `port/effects/wind_batch.h` | [details](world-drawing.md#10-particles-between-pictures) |
| Lighter smoke | – | SMOKE LIGHT leaves out part of the smoke | Agreed, off by default | – | `O_thin_smoke` | `source/render/render_sprite.c` | [details](display.md#1-settings) |

## Chip commands

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Repeated state | Direct3D sends what the chip already has | Left out | Exact | .10 ms of chip time | `O_known_state` | `port/chip/d3d_fast.c`, `port/chip/known_state.h` | [details](world-drawing.md#7-talking-to-direct3d-and-the-chip) |
| Direct3D functions | 14 general functions | Faster versions | Exact | – | – | `port/chip/d3d_fast.c` | [details](memory-and-disk.md#library-functions) |
| Refused commands | The console stops | Noted, and the game goes on | Exact as long as nothing is refused | – | – | `port/chip/refused_commands.h` | [details](memory-and-disk.md#library-functions) |
| Clock of the chip | 233 MHz | 266 MHz can be chosen, at the player's own risk | Exact | 5.9 and 7.5 % longer pictures at 233 than at 266 | menu, `O_gpu_clock` | `port/system/frame.c` | [details](memory-and-disk.md#clock-of-the-graphics-chip-o_gpu_clock-o_fan_speed) |

## Collision and objects

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Level tree | Planes and nodes in two tables, always from the root | Side by side, starting deeper | Exact | – | `O_fast_tree_walk`, `O_start_nodes`, `O_point_starts` | `port/collision/fast_walk.h`, `port/collision/start_node.h`, `port/collision/point_starts.h` | [details](simulation-and-timing.md#31-collision-with-the-level) |
| Far surfaces | All edges tested | A ball around each surface first | Exact | – | `O_surface_spheres` | `port/collision/surface_spheres.h` | [details](simulation-and-timing.md#31-collision-with-the-level) |
| Ground under characters | Looked for in every step | Kept while the character stays near | Exact | – | `O_kept_ground_tree`, `O_kept_ground_answers`, `O_lean_ground` | `port/collision/kept_ground_tree.h`, `port/collision/kept_ground_answers.h` | [details](simulation-and-timing.md#31-collision-with-the-level) |
| Objects near a line | Each object read from its own place | Bounding balls packed, four at a time | Exact | – | `O_packed_spheres` | `port/collision/packed_spheres.h`, `port/collision/near_objects.h` | [details](simulation-and-timing.md#32-collision-with-objects) |
| Explosions | Four rays always | As many as needed | Exact | – | – | `source/objects/damage.c` | [details](simulation-and-timing.md#32-collision-with-objects) |
| Active objects | The whole table several times a step | One bit for each | Exact | – | – | `port/simulation/object_bits.h` | [details](simulation-and-timing.md#34-objects) |
| Resting scenery | Updated in each step | Passed over while nothing changes | Exact | – | `O_still_objects`, `O_unread_scenery` | `port/simulation/still_scenery.h`, `port/simulation/resting_objects.h` | [details](simulation-and-timing.md#34-objects) |
| Bones | Through memory, for all | In registers, and only when asked for | Exact | – | `O_still_objects` | `port/simulation/object_bones.h`, `port/simulation/bones_on_demand.h` | [details](simulation-and-timing.md#34-objects) |
| Lists of clusters | Followed from the start to take one out | The one before is remembered | Exact | – | – | `port/simulation/object_list_links.h` | [details](simulation-and-timing.md#34-objects) |
| Lights on moving objects | Out of all lists and back in each step | Renewed in place | Exact | – | `O_moving_lights` | `port/simulation/moving_relink.h`, `port/simulation/moving_lamps.h` | [details](simulation-and-timing.md#34-objects) |
| Animation | Numbers unpacked one by one, angles worked out again | Whole rotations; the last 64 angles kept | Exact | – | – | `port/simulation/unpack_rotations.h`, `port/simulation/kept_angles.h` | [details](simulation-and-timing.md#35-characters-bodies-and-animation) |
| Aiming help | Searched all objects in view | Asks the characters first | Exact | – | `O_aim_targets` | `port/simulation/aim_targets.h` | [details](simulation-and-timing.md#36-aiming-help-sourcegameaim_assistc-portsimulationaim_targetsh-o_aim_targets) |
| Scripts | All looked at in each step | A table of wake-up times | Exact | – | – | `source/hs/hs_runtime.c` | [details](simulation-and-timing.md#37-scripts-sourcehshs_runtimec) |
| Very small numbers | 150 cycles for each multiplication, for ever | The end state is recognized | Exact | – | – | `source/items/items.c` | [details](simulation-and-timing.md#38-numbers) |

## AI and sound

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Lines of sight | Full collision search | Stops as soon as the answer is known | Exact | – | `O_line_of_sight`, `O_packed_sight_spheres` | `port/simulation/line_of_sight.h` | [details](simulation-and-timing.md#33-characters-minds-sourceai) |
| Looking around | Looked at some 370 objects | Skips the scenery | Exact | – | `O_scenery_tail` | `port/simulation/scenery_tail.h` | [details](simulation-and-timing.md#33-characters-minds-sourceai) |
| Finding a way | Visited every surface in reach | Only as far as asked | Exact | – | `O_short_path_search` | `source/ai/path.c` | [details](simulation-and-timing.md#33-characters-minds-sourceai) |
| Ways around obstacles | Up to 2,800 rays, one edge at a time | Four edges at once | Exact | – | `O_flat_rays` | `port/collision/flat_rays.h` | [details](simulation-and-timing.md#33-characters-minds-sourceai) |
| Heads and bodies of others | Looked up by name, whole matrices | The place on the bone kept | Exact | – | `O_unit_spots` | `port/simulation/unit_spots.h` | [details](simulation-and-timing.md#33-characters-minds-sourceai) |
| Direction of sounds | 19 values over a slow bus for each voice and picture | Only when they change | Exact | – | `O_kept_ear_filters` | `port/sound/ear_filters.h` | [details](memory-and-disk.md#sound) |
| Muffled sounds | Wall test in each picture | Answer used in up to 3 pictures | Nearly: up to 2 pictures late | – | `O_kept_sound_lines` | `source/sound/game_sound.c` | [details](memory-and-disk.md#sound) |
| New sounds | Long wall test for each | Short test, none for sounds too far away | Nearly: rarely the muffling of another sound near it is up to 2 pictures newer | – | `O_new_sound_lines` | `source/sound/game_sound.c`, `source/sound/sound_manager.c` | [details](memory-and-disk.md#sound) |

## Memory

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Model corners | 32 bytes each | 24 bytes, no doubles, no models that never appear | Exact | 828 to 2,024 KB for each level | `O_slim_corners` | `port/models/slim_corners.h`, `port/models/slim_corners_pack.h`, `port/models/unused_models.h` | [details](memory-and-disk.md#model-corners-o_slim_corners-default-2) |
| Collision data | 32-bit numbers | 16-bit numbers | Exact | 743 to 1,176 KB for each level | `O_packed_bsp` | `port/collision/packed_bsp_load.h` | [details](memory-and-disk.md#collision-data-o_packed_bsp-default-1) |
| Idle memory | Taken all the time | Used twice, or taken when needed | Exact | 424 KB | `O_idle_memory` | `port/memory/idle_memory.h` | [details](memory-and-disk.md#memory-that-is-idle-most-of-the-time-o_idle_memory-default-3) |
| Idle tables | In memory all the time | Their pages are given back | Exact | 124 KB | `O_idle_pages` | `port/memory/idle_pages.h` | [details](memory-and-disk.md#tables-that-give-their-pages-back-o_idle_pages-default-3) |
| Texture pages | 16 KB | 4 KB | Exact | about 12 % less for the same textures | – | `source/cache/xbox_texture_cache.c` | [details](memory-and-disk.md#smaller-pages) |
| Texture cache | One block | Several pieces | Exact | 3,740 KB more on b30 | `O_texture_pieces` | `port/memory/texture_pieces.h` | [details](memory-and-disk.md#a-cache-made-of-several-pieces-o_texture_pieces-default-3) |
| Full texture cache | Striped stand-in | The texture itself, softer for a while | Agreed | – | `O_softer_textures` | `port/memory/softer_textures.h` | [details](memory-and-disk.md#when-the-cache-is-full-o_softer_textures-default-3) |
| Page tables | 4 KB pages | 4 MB pages where possible | Exact | – | `O_large_pages` | `port/system/frame.c` | [details](memory-and-disk.md#large-pages-o_large_pages-default-1) |
| Rarely used code | Built for speed | Built small, by a profile | Exact | about 180 KB | – | `build/build.py` | [details](build-and-patcher.md#the-steps) |
| Code of the game step | Built for speed | Built small | Exact | 36 KB with the present profile | – | `build/build.py` | [details](build-and-patcher.md#the-steps) |
| Network updates | Room for 128 always | 32, and 128 in a network game | Exact | – | – | `source/game/player_queues_new.c` | [details](simulation-and-timing.md#39-less-memory) |

## Disk and checkpoints

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Checkpoint | Stood still for about 120 ms | Written while the game goes on | Exact | the stop of about 120 ms | `O_background_checkpoint` | `port/disk/checkpoint.h` | [details](memory-and-disk.md#writing-a-checkpoint-without-a-stop-o_background_checkpoint-default-3) |
| Copying a level | Read, unpacked and wrote mostly in turns | At the same time, with faster unpacking | Exact | c10: about 20.4 to 11.9 s | – | `source/cache/cache_files_decompress_windows.c` | [details](memory-and-disk.md#copying-a-level-to-the-cache-always-on) |
| Levels kept unpacked | Two campaign levels | All ten, if there is room beside the game | Exact | 0.4 to 0.5 s instead of 7 to 13 s of copying | `O_level_cache` | `port/disk/level_cache.h` | [details](memory-and-disk.md#every-campaign-level-stays-unpacked-o_level_cache-default-1) |
| Which level is replaced | The one copied first | The one not played for the longest time | Exact in play | – | – | `source/cache/cache_files_windows.c` | [details](memory-and-disk.md#copying-a-level-to-the-cache-always-on) |
| Failed copies | Could wait for ever | End with an error | Exact otherwise | – | – | `source/cache/cache_files_decompress_windows.c` | [details](memory-and-disk.md#copying-a-level-to-the-cache-always-on) |
| Log lines | – | Written by a thread; a direct write costs 10 to 50 ms | Exact | – | `O_background_log` | `port/system/log_and_crash.c` | [details](memory-and-disk.md#disk) |
| Debug file `stabbed.txt` | Written while playing | Not written | Exact | – | `O_quiet_disk` | `source/cache/xbox_texture_cache.c` | [details](memory-and-disk.md#disk) |

## Menu and HUD

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Flat things in 16:9 | Placed for 4:3 | Right shape, kept at their side of the screen | Agreed | – | – | `port/display/widescreen.h` | [details](display.md#4-flat-drawing-in-widescreen) |
| HUD, letters, menu pictures | Made for 640x480 | Redrawn on the console at screen size | Agreed | – | `O_sharp_pictures` | `port/hud/sharp_shapes.h`, `port/menu/sharp_pictures.h` | [details](display.md#5-sharp-hud-letters-and-menu-pictures) |
| Empty parts of HUD pictures | Blended | Left out | Exact | – | `O_unseen_dots` | `port/hud/visible_part.h` | [details](display.md#6-savings-in-flat-drawing) |
| Settings | – | Pages in the main menu and the pause menu, and buttons that reset them | Agreed | – | – | `port/menu/settings_screens.h`, `port/menu/settings_panel.h` | [details](display.md#1-settings) |
| Logo | A small packed picture | Redrawn on the first start | Agreed | – | – | `port/menu/first_start.c`, `port/menu/logo_shapes.h` | [details](display.md#9-setup-before-the-first-menu) |
| Frame counter | – | Can be switched on | Agreed | 5.8 µs of processor time a picture, 13.1 before | `O_frame_counter` | `port/display/frame_counter.h` | [details](display.md#8-frame-counter) |

## Film

| Subject | What the original did | What we do | Same result? | Gain | Option | Files | Details |
|---|---|---|---|---|---|---|---|
| Enhanced intro | 640x480 at 30 per second | If wanted, made again on the console: 1280x960 at 60 | Agreed, off by default | – | menu | `port/film/film_make.c`, `port/film/film_play.c` | [details](display.md#10-the-enhanced-intro-film) |
| Late controller | Connecting one stopped the film | The film goes on | Agreed | – | – | `source/bink/bink_playback.c` | [details](display.md#playing-it) |

## Agreed differences

These differ from the original on purpose:

- resolution, shape and frame rate of the picture; moving things are shown up to one step (33 ms) late at 60 pictures;
- HUD, letters, menu pictures and logo are sharper;
- the loading screen runs at 60 and starts to move earlier;
- when texture memory is full, a texture is soft for a moment instead of striped;
- the intro film is not stopped by a controller that connects late, and can be replaced by an enhanced version;
- the level that is replaced in the disk's cache is the one not played for the longest time;
- the settings DETAIL and SMOKE lower the picture's quality if the player wants that.

Small differences that come from optimizations: [Known limits of world drawing](world-drawing.md#known-limits).

## Known limits

- **One console.** Everything was tested and measured on one console, with Project Stellar installed. Other consoles, an original hard drive, and a console without Stellar have not been tried.
- **System link has not been tested yet.** With the original game on the other console, the different rounding of the arithmetic could matter. Reports are welcome. [Details](simulation-and-timing.md#the-same-as-the-original-program)
- **Not bit for bit the original's run.** The rules are the same, but the same inputs lead to another run of a battle after a while. [Details](simulation-and-timing.md#2-is-it-still-the-same-game)
- **Multiplayer maps and languages other than English** were not tested as a whole. Split screen was tried with one to four players on Blood Gulch, and co-op on "Halo". With four players the rate falls below 60 at 720 lines, and at 480 lines in heavy scenes. System link was not tried with a second console.
- **USA discs only.** The patcher and the build accept the `default.xbe` of all three USA printings. The versions of other regions are different programs and are not supported. [Details](build-and-patcher.md#safety)
- **Short jumps.** An object moved by less than 5 units in one step is drawn once halfway. [Details](simulation-and-timing.md#known-limits)
- **Hidden models.** A wall that is solid but not drawn would hide the models behind it. None is known. [Details](world-drawing.md#leaving-out-hidden-models)
- **The film file stays** when ENHANCED INTRO goes back to OFF. [Details](display.md#11-known-limits)
- **0.83.0 restarts the console** when more than 768 lens flares are in view: in the hangar of the first level's opening film and at the end of the final drive. Fixed in 0.83.1. [Details](memory-and-disk.md#large-pages-o_large_pages-default-1)
- **0.83.0 can also restart the console in the multiplayer lobby** while it waits for players: a message sent every 5 seconds was read into a place that is 2 bytes too short. The original game has the same mistake, but there it does no harm. Fixed in 0.83.1, without changing what is sent. **File:** `source/networking/network_messages.h`.
- **1280x720 does not hold 60** in heavy scenes. 854x480 is the recommended resolution, and even there heavy battles fall below 60.
- **1080 lines** are experimental: often about 15 pictures per second, less in heavy scenes, and the game itself slows down below 15. [Details](display.md#2-modes)

## Tried and dropped

So that nobody has to try them again without a new idea:

| Idea | Why it was dropped |
|---|---|
| Smoke in a buffer of half the size | The depth of every pixel has to be compared when it is put back: 13.6 ms more at one frozen moment |
| The chip's own "call" and "return" for kept lists | The chip hangs at the second use. Plain jumps work |
| Remembering the answers of sphere tests | No gain |
| Pieces of models outside the view | .9 % slower |
| Testing for shadows before the model is drawn | Between .2 % faster and .5 % slower |
| Another order of triangles in models | .2 % more pictures per second, for 1.44 times the memory for corner numbers |
| Cutting sprites at the edge of the picture | .39 ms more |
| Sprites cut along their outline (`O_sprite_outlines`) | No gain; still there, off |
| Shorter lightmap and wall shaders (`O_short_lightmap_shader`, `O_short_wall_shader`) | No gain; still there, off |
| Skipping dots of highlights and reflections whose mask is 0 | The mask is hardly ever 0, and marking them costs 1.4 to 3.9 ms |
| Walls before models | Up to 1.3 ms slower |
| A depth window for lights and shadows | No difference |
| Joining more wall passes (`O_merged_wall_passes`) | Not exact to the pixel; off |
| Drawing the ground in one pass | The picture differed |
| Leaving out parts of which nothing seems visible (`O_unseen_parts`) | Hides glowing displays and lights; off |
| Depth buffer without the chip's compression | 13 % slower |
| 16-bit colour | Wrong tints: reflections need the alpha of the picture, which it does not have |
| Loading only the visible detail levels of textures | Does not pay: up to 720 lines the memory is enough |
| Smaller or scattered sound cache, rarely used level data on the disk (`O_scattered_sound_cache`, `O_cold_pages`) | Only useful for 1080 lines; off |
| Splitting or reordering disk reads (`O_ordered_reads`) | No gain: finding the place costs most; off |
| Reading memory ahead of its use in more places | Exactly nothing on the console, though a calculation had promised .5 ms |
| Joining decals that lie close together | No gain, and up to 6 of 255 different |
| Leaving out needless work for parts of models | No gain on the console |
