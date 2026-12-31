# Files

Where things are in the repository. Which files belong to which subject is also said at the end of each part of the subject pages.

## The repository

| Path | Contents |
|---|---|
| [`README.md`](../README.md), [`CHANGELOG.md`](../CHANGELOG.md), [`CONTRIBUTING.md`](../CONTRIBUTING.md), [`CREDITS.md`](../CREDITS.md), [`LICENSE`](../LICENSE) | what it is, what changed, how to work on it, whose work it builds on, AGPL-3.0 |
| [`build.sh`](../build.sh) | builds the program from your own `default.xbe` |
| `build/` | `build.py` (compiles), `mkxbe.py` (merges), `libsyms.json` (addresses of the library functions), `halo.profdata` (the compiler's profile), `retail.sha256` (the supported originals), `gen/` (replacements for headers) |
| `docs/` | these pages |
| `patcher/` | the web page, and the script that makes its data |
| `patches/` | our changes to the decompiled game, one file for each folder below `source/`, and to the headers of OpenCE |
| `src/port/` | our own code, see below |
| `tools/film/` | makes the table of motion for the intro film |
| `tools/compare_programs.py` | shows whether two builds are the same, see [Same program](build-and-patcher.md#same-program) |
| `.clang-format` | the form of our code |

## Our code: `src/port`

Files marked "(off)" belong to an option that is off by default. How the files are included is described in [architecture.md](architecture.md#6-how-our-code-is-included).

### `port/chip`

Commands to the graphics chip and faster Direct3D functions.

| File | What it does |
|---|---|
| `port/chip/clear_shader_state.h` | Clears a pixel shader's description in place |
| `port/chip/corner_lists.c` | Corner lists kept in the chip's own form |
| `port/chip/corner_places.h` | Where the parts of a corner lie, from a small table |
| `port/chip/d3d_fast.c` | Faster versions of functions of the Direct3D library, and the table of hooks |
| `port/chip/kept_programs.h` | Vertex programs kept in memory, jumped to instead of copied |
| `port/chip/known_state.h` | Does not send again what the chip already has |
| `port/chip/program_reuse_options.h` | The switch for `corner_places.h` and `kept_programs.h` |
| `port/chip/refused_commands.h` | A command the chip refuses is noted instead of freezing the console |
| `port/chip/short_vertex_programs.h` | Data: vertex programs without what a model does not need |
| `port/chip/short_vertex_programs_more.h` | Data: programs for parts that need less still |

### `port/collision`

Collision with the level and with objects.

| File | What it does |
|---|---|
| `port/collision/cluster_ways.h` | Which clusters a sphere reaches, from a packed table |
| `port/collision/fast_walk.h` | The two walks down a collision tree |
| `port/collision/flat_rays.h` | Rays along the ground for ways around things, four edges at once |
| `port/collision/kept_ground_answers.h` | The answer kept for bipeds that hardly move |
| `port/collision/kept_ground_tree.h` | The ground around a biped kept from step to step |
| `port/collision/crowd_ground.h` | The same for a crowd: 64 characters, in one ring |
| `port/collision/limp_packs.h` | What a falling body can touch, tested four at a time |
| `port/collision/model_boxes.h` | Boxes around the solid parts of object models |
| `port/collision/near_objects.h` | Which objects of a cluster are near enough to test |
| `port/collision/packed_bsp_load.h` | Packs it when a level loads |
| `port/collision/packed_bsp_nodes.h` | Collision data with 16-bit numbers: nodes and how to read them |
| `port/collision/packed_bsp_surfaces.h` | The same: leaves, references, surfaces, edges |
| `port/collision/packed_spheres.h` | Bounding spheres of each cluster's objects, four at a time |
| `port/collision/near_briefs.h` | The same spheres in few bytes, to find the near ones |
| `port/collision/point_starts.h` | The switch for points and particles that start deeper in the tree |
| `port/collision/start_node.h` | Where to start in the level's tree for a small cube |
| `port/collision/surface_spheres.h` | Spheres around level surfaces, to pass over far ones |

### `port/disk`

Checkpoints and reading ahead.

| File | What it does |
|---|---|
| `port/disk/checkpoint.h` | A checkpoint written while the game plays on |
| `port/disk/early_textures.h` | Two sorts of textures asked for before they are needed (off) |
| `port/disk/level_cache.h` | Every campaign level keeps its unpacked copy in the `cache` folder beside the game |

### `port/display`

Video modes, screen buffers, pictures between steps, the frame counter.

| File | What it does |
|---|---|
| `port/display/buffer_placement.h` | Where depth buffer and shadow picture lie in the memory banks |
| `port/display/frame_counter.h` | The counter of pictures per second |
| `port/display/interpolation.h` | Pictures between the game's 30 steps per second |
| `port/display/output.h` | The picture's own buffers at 480 to 1080 lines, coarse shading by phase, scaling and showing |
| `port/display/row_ends.h` | 1080 lines: memory at the ends of the picture's rows, for textures (off) |
| `port/display/third_buffer.h` | A third screen buffer taken from texture memory |
| `port/display/widescreen.h` | Sizes and factors for 16:9; included before every source file |

### `port/effects`

Particles, smoke and other effects.

| File | What it does |
|---|---|
| `port/effects/batched_particles.h` | All particles of one kind placed in one go |
| `port/effects/black_dots.h` | Dots of added effects that add nothing are dropped |
| `port/effects/cloud_layers.h` | Clouds of dust gathered in a small picture |
| `port/effects/effect_run_options.h` | The switch for effect_runs.h |
| `port/effects/effect_runs.h` | Small effects that follow one another share what is set for them |
| `port/effects/layer_pairs.h` | The fire and the smoke of one puff in one pass (off) |
| `port/effects/particle_update.h` | Moving particles: declarations and switch |
| `port/effects/particle_update_step.h` | Moving particles, three axes at a time, collision only where possible |
| `port/effects/smoke_depth.h` | Soft smoke drawn plainly where nothing is near it |
| `port/effects/sprite_depths.h` | The same for parts of a group, so that one far puff does not make all of them expensive |
| `port/effects/wind_batch.h` | Wind for many points in one go |

### `port/film`

The enhanced intro film.

| File | What it does |
|---|---|
| `port/film/film_between.h` | Makes the pictures between two others, for 60 per second |
| `port/film/film_enlarge.h` | Makes one film picture large, straight to DXT1 |
| `port/film/film_format.h` | The stored film's format |
| `port/film/film_make.c` | Makes the enhanced intro film from the player's own copy |
| `port/film/film_motion.tab` | Data: table of motion for the film, made by tools/film |
| `port/film/film_play.c` | Plays the stored film, in time with the original one's clock and sound |
| `port/film/film_unpack.h` | Unpacks one picture of the stored film |

### `port/hud`

The displays over the game.

| File | What it does |
|---|---|
| `port/hud/motion_sensor_blips.h` | All marks of the motion sensor in one draw (off) |
| `port/hud/sharp_shapes.h` | Redraws the shapes of HUD pictures at screen size |
| `port/hud/sharp_shapes_draw.h` | The game's side of it: which pictures, when, where they are kept |
| `port/hud/visible_part.h` | Draws only the part of a HUD picture that is not empty |

### `port/memory`

Saving and sharing memory, the texture cache.

| File | What it does |
|---|---|
| `port/memory/cold_pages.h` | Level data taken out of memory and fetched again: interface (off) |
| `port/memory/calm_textures.h` | 1080 lines: no texture in use is pushed out (off) |
| `port/memory/cold_pages_code.h` | The code for it (off) |
| `port/memory/idle_memory.h` | Memory that lies idle most of the time, used twice |
| `port/memory/idle_memory_code.h` | The code for it |
| `port/memory/idle_pages.h` | Tables that give their pages back while nobody needs them: interface |
| `port/memory/idle_pages_code.h` | The code for it |
| `port/memory/lent_sound_cache.h` | Sound cache in free level memory (off) |
| `port/memory/softer_textures.h` | Texture memory full: a texture without its finest levels for a while |
| `port/memory/texture_pieces.h` | The texture cache in several pieces of memory: interface |
| `port/memory/texture_pieces_code.h` | The code for it |

### `port/menu`

Settings, the work before the first menu, menu pictures.

| File | What it does |
|---|---|
| `port/menu/display_settings.c` | The player's display settings: file, defaults, restart, display modes |
| `port/menu/first_start.c` | Work before the first menu: logo and intro film made and stored |
| `port/menu/logo_shapes.h` | The menu's logo redrawn from the player's own picture at any size |
| `port/menu/settings_panel.h` | SETTINGS in the pause menu: the display settings in a level |
| `port/menu/settings_screens.h` | The settings pages of the main menu |
| `port/menu/sharp_pictures.h` | Redraws the menu's coloured pictures at screen size |
| `port/menu/sharp_pictures_draw.h` | The game's side of it |

### `port/models`

Drawing models.

| File | What it does |
|---|---|
| `port/models/bone_constants.h` | Bones worked out and prepared for the chip in one pass |
| `port/models/hidden_models.h` | Models wholly behind the level are not drawn |
| `port/models/model_groups.h` | Models looked up in groups, then drawn |
| `port/models/model_send_options.h` | The switch for faster sending of a model's constants and texture state |
| `port/models/part_heads.h` | What never changes about a model's part, in 32 bytes; words for reading ahead |
| `port/models/part_look.h` | What drawing needs of a shader, in 128 bytes |
| `port/models/part_look_make.h` | Makes those records |
| `port/models/part_look_texture.h` | Texture motion from those records |
| `port/models/part_spheres.h` | A sphere around each part's box, for a quicker look at what is in view |
| `port/models/shader_motion.h` | Texture animation of model shaders without needless sums |
| `port/models/short_model_shaders.h` | Shorter pixel shaders for models |
| `port/models/slim_corners.h` | Model corners of 24 instead of 32 bytes: the form |
| `port/models/slim_corners_pack.h` | Packs them when a map loads |
| `port/models/strips.h` | Runs of a model part that cannot be seen: shared part (off) |
| `port/models/strips_lists.h` | Finds, makes and draws the runs (off) |
| `port/models/strips_seen.h` | Which runs can be seen (off) |
| `port/models/unused_models.h` | Table of models that nothing in a level can create |

### `port/simulation`

Faster ways through the 30 steps per second.

| File | What it does |
|---|---|
| `port/simulation/aim_targets.h` | Targets of the aim assist |
| `port/simulation/bones_on_demand.h` | Bones placed only when somebody asks |
| `port/simulation/kept_angles.h` | Last answers of direction to angles |
| `port/simulation/lazy_firing_positions.h` | Which place to fight from, without searching the way to all of them |
| `port/simulation/line_of_sight.h` | Is something between two points, for soldiers' eyes and sounds |
| `port/simulation/sight_bundle.h`, `port/collision/sight_bundle.h` | Four lines of sight to the player answered by one walk |
| `port/simulation/moving_lamps.h` | Where the light of a moving object is |
| `port/simulation/moving_relink.h` | Lights of moving objects put back into the same clusters directly |
| `port/simulation/object_ahead.h` | Fetches what the update of an object reads next |
| `port/simulation/object_bits.h` | Which objects a step has to look at, one bit each |
| `port/simulation/object_bones.h` | Placing the bones of an object |
| `port/simulation/object_list_links.h` | Taking an object out of a cluster's list without walking it |
| `port/simulation/object_relink.h` | Characters and projectiles put back on the map in place |
| `port/simulation/resting_objects.h` | Bones of things that lie still are not placed again |
| `port/simulation/scenery_tail.h` | Skips the scenery at the end of a cluster's list when soldiers look around |
| `port/simulation/still_scenery.h` | Scenery that has not changed is not updated |
| `port/simulation/trickle.h` | Fetches a line of memory at a time from loops that calculate |
| `port/simulation/unit_spots.h` | Where the head and the middle of a character are |
| `port/simulation/unpack_rotations.h` | Unpacks whole rotations of animations at once |

### `port/sound`

Sound.

| File | What it does |
|---|---|
| `port/sound/ear_filters.h` | Filters for a sound's direction sent only when they change |
| `port/sound/scattered_sound_cache.h` | The sound cache in scattered pages (off) |
| `port/sound/sound_random.h` | Random numbers of the sounds' own (off) |

### `port/system`

What all parts share: options, end of a picture, log, C library.

| File | What it does |
|---|---|
| `port/system/common_symbols.c` | Definitions of globals that the decompilation only declares |
| `port/system/fast_libc.c` | C library functions the game calls often |
| `port/system/frame.c` | End of a picture: time stamps, dynamic detail, large pages, clock of the graphics chip; debug link and benchmark in test builds |
| `port/system/kernel.h` | Files by their full name, for our `.c` files: the console's own functions |
| `port/system/kernel_glue.c` | What neither the game's libraries nor the C library supplies |
| `port/system/large_pages_guard.h` | Loads the kernel's page directory before calls that may move a page table |
| `port/system/library.h` | Names for addresses in Direct3D and the film and sound libraries, commands and registers of the chip, page tables |
| `port/system/log_and_crash.c` | Start of the program, log files, crash report |
| `port/system/freeze_report.h` | Notes where everything waits when the picture stands still, and the speed once a minute |
| `port/system/port.h` | Phases of a picture, options, settings: what all our files share |
| `port/system/processor.h` | The processor's clock, interrupts and write protection |
| `port/system/version.h` | The version players see under SETTINGS, ABOUT |
| `port/system/stall_log.h` | Records the last stalls over 3 ms |
| `port/system/wait_log.h` | Records waits over 5 ms and what was waited for |

### `port/test`

Only for the test build and offline checks.

| File | What it does |
|---|---|
| `port/test/benchmark_player.h` | The benchmark's player |
| `port/test/debug_font.h` | Data: letters for lines of text in test builds |
| `port/test/level_data_probe.h` | Watches how animations and models are used |
| `port/test/texture_pieces_test.h` | Offline check of texture_pieces_code.h |

### `port/world`

Drawing the level, lights, shadows and fog.

| File | What it does |
|---|---|
| `port/world/fog_pass.h` | The fog pass only where fog can be |
| `port/world/kept_triangles.h` | Triangle lists of the level kept from picture to picture |
| `port/world/light_job.h` | What describes one light or shadow |
| `port/world/light_rectangle.h` | Light and shadow passes only inside the rectangle they can change; film bars |
| `port/world/light_shape.h` | The shape of a light or shadow, given to light_triangles.h |
| `port/world/light_triangles.h` | Which triangles a moving light or a shadow really changes |
| `port/world/light_lists.h` | The same for many moving lights at once, with little work for the processor |
| `port/world/quick_lists.h` | The same in half the room and with less waiting for memory |
| `port/world/marked_surfaces.h` | List of the words that mark visible surfaces |
| `port/world/scene_savings.h` | The switch for four savings in visibility, fog, displays and page tables |
| `port/world/shadow_surfaces.h` | Surfaces near a moving shadow kept from picture to picture |
| `port/world/shadow_boxes.h` | Surfaces near small shadows, from boxes that all shadows share |
| `port/world/unseen_dots.h` | The switch for dots and draws that change nothing: HUD, sky, decals, masks, flares |
| `port/world/unseen_dots_code.h` | The functions for it |

## Changed files of the game

155 files below `source/` differ from the decompilation. They are not in the repository; `patches/` holds only the changes.

| Folder | Files |
|---|---|
| `source/ai` | `actions.c`, `actor_combat.c`, `actor_firing_position.c`, `actor_looking.c`, `actor_perception.c`, `actors.c`, `ai.c`, `path.c`, `path.h`, `path_smoothing.c`, `path_structure_bsp.c`, `props.h` |
| `source/bink` | `bink_playback.c` |
| `source/bitmaps` | `bitmap_drawing.c`, `bitmap_group.c` |
| `source/bungie_net` | `network/transport_endpoint_winsock.c` |
| `source/cache` | `cache_files.c`, `cache_files_decompress_windows.c`, `cache_files_windows.c`, `physical_memory_map.c`, `xbox_sound_cache.c`, `xbox_texture_cache.c` |
| `source/camera` | `dead_camera.c`, `following_camera.c`, `observer.c`, `observer.h` |
| `source/cseries` | `cseries.h`, `errors.c` |
| `source/cutscene` | `cinematics.c` |
| `source/effects` | `contrails.c`, `decals.c`, `particle_systems.c`, `particles.c`, `weather_particle_systems.c` |
| `source/game` | `aim_assist.c`, `cheats.c`, `game.c`, `game_time.c`, `player_control.c`, `player_queues_new.c` |
| `source/hs` | `hs_library_external.c`, `hs_library_internal_runtime.h`, `hs_runtime.c` |
| `source/input` | `input_abstraction.c`, `input_xbox.c` |
| `source/interface` | `first_person_weapons.c`, `hud.c`, `hud_draw.c`, `hud_nav_points.c`, `hud_unit.c`, `interface.c`, `marketing_and_strategic_business_development.c`, `motion_sensor.c`, `progress_bar.c`, `ui_widget.c`, `ui_widget.h`, `ui_widget_event_handler_functions.c`, `ui_widget_game_data_input_functions.c`, `ui_widget_group.h` |
| `source/items` | `items.c` |
| `source/main` | `debug_keys.c`, `main.c`, `main.h` |
| `source/math` | `periodic_functions.c`, `real_math.h` |
| `source/memory` | `crc.c`, `data.c`, `lruv_cache.c`, `lruv_cache.h`, `zlib/infblock.c`, `zlib/infcodes.c`, `zlib/inffast.c`, `zlib/inffast.h`, `zlib/inffixed.h`, `zlib/inftrees.h`, `zlib/infutil.c` |
| `source/models` | `model_animation_definitions.c`, `model_animations.c`, `models.c` |
| `source/networking` | `network_messages.c`, `network_messages.h` |
| `source/objects` | `damage.c`, `object_lights.c`, `object_lights.h`, `objects.c`, `reference_lists.h`, `scenery.c`, `widgets/glow.c`, `widgets/light_volumes.c` |
| `source/physics` | `breakable_surfaces.c`, `bsp2d.c`, `bsp2d.h`, `bsp3d.c`, `bsp3d.h`, `collision_bsp.c`, `collision_bsp_definitions.c`, `collision_bsp_definitions.h`, `collision_debug.c`, `collision_features.c`, `collisions.c` |
| `source/rasterizer` | `rasterizer_cinematics.c`, `rasterizer_frame_statistics.c`, `rasterizer_lights.c`, `rasterizer_memory_pool.c`, `rasterizer_text.c`, `rasterizer_transparent_geometry.c`, `xbox/rasterizer_xbox.c`, `xbox/rasterizer_xbox.h`, `xbox/rasterizer_xbox_active_camouflage.c`, `xbox/rasterizer_xbox_decals.c`, `xbox/rasterizer_xbox_draw_primitives.c`, `xbox/rasterizer_xbox_dynavobgeom.c`, `xbox/rasterizer_xbox_environment.c`, `xbox/rasterizer_xbox_environment_fog.c`, `xbox/rasterizer_xbox_hardware_bitmaps.c`, `xbox/rasterizer_xbox_lights.c`, `xbox/rasterizer_xbox_models.c`, `xbox/rasterizer_xbox_motion_sensor.c`, `xbox/rasterizer_xbox_plasma_energy.c`, `xbox/rasterizer_xbox_screen_effect.c`, `xbox/rasterizer_xbox_shadows.c`, `xbox/rasterizer_xbox_text.c`, `xbox/rasterizer_xbox_transparent_geometry.c`, `xbox/rasterizer_xbox_vertex_shaders.c`, `xbox/rasterizer_xbox_vertex_shaders.h`, `xbox/rasterizer_xbox_vertex_shaders_initialize.c`, `xbox/rasterizer_xbox_vertex_shaders_runtime.c`, `xbox/rasterizer_xbox_water.c`, `xbox/rasterizer_xbox_widgets.c` |
| `source/render` | `render.c`, `render.h`, `render_cameras.c`, `render_contrails.c`, `render_debug.c`, `render_objects.c`, `render_particles.c`, `render_sky.c`, `render_sprite.c` |
| `source/saved games` | `game_state.c`, `game_state_xbox.c` |
| `source/shell` | `shell_xbox.c` |
| `source/sound` | `game_sound.c`, `sound_definitions.c`, `sound_dsound_xbox.c`, `sound_manager.c`, `sound_manager.h` |
| `source/structures` | `cluster_partitions.c`, `leaf_map.c`, `structure_detail_objects.c`, `structure_render.c`, `structure_visibility.c`, `structures.c` |
| `source/text` | `text_group.c`, `text_group.h`, `unicode.c` |
| `source/units` | `biped_limp_noodle.c`, `biped_limp_noodle.h`, `bipeds.c`, `units.c` |
