# Drawing the 3D world

This page describes our changes to how the game draws levels, models, lights, shadows, fog and effects.

Paths beginning with `port/` are our own code, in `src/port/` of this repository. Paths beginning with `source/` are the decompiled game with our changes, see [Our code and the game's](architecture.md#6-how-our-code-is-included). Options are explained in [options.md](options.md).

## Background

The console has one 733 MHz processor, a graphics chip called NV2A, and 64 MB of memory that both share. A picture at 60 per second has 16.7 ms. Three things cost most:

- **Memory traffic.** On the chip, shading instructions matter little. Reading and writing depth, colour and textures matters a lot.
- **Corners (vertices).** The cost of a model is roughly the number of corners times the length of the corner program.
- **Waiting for memory on the processor.** It has a small cache, so touching less data is worth more than doing less arithmetic.

Words used here:

| Word | Meaning |
|---|---|
| Push buffer | The list of commands that the processor writes and the chip reads |
| Corner program | Vertex shader |
| Level section | The part of a map that is loaded at one time (BSP) |
| Cluster, portal | A room-like part of a level section, and an opening between two of them |
| Collision tree | The game's own data about what is solid |
| Lines | Height of the output picture: 480, 540 or 720 |
| Block shading | One shading result for 2x2 pixels |

### Options

Most changes have an option in `port/system/port.h`, with its default in `port/system/frame.c`. Option 0 normally means the old way. Players only have the display settings menu; the other options keep their defaults. The test build can change them while the game runs.

Some options cost the processor time to save chip time. They are read through `PORT_TIGHT`, and act only while the chip needs more than `O_tight_from` (165 = 16.5 ms) for a picture. They stop when 13 pictures in a row stayed below four fifths of that. The picture should be the same either way. This applies to `O_known_state`, `O_smoke_depth` and one part of `O_shadow_model_detail`.

### About the numbers

All figures were measured on a real console during development, on older builds. Most come from one heavy beach battle in the level "The Silent Cartographer", with the chip at 266 MHz. "Frozen moment" means the game was stopped at one point and the same picture was drawn again and again. Gains do not add up. "Not measured separately" means that no figure for that change alone is known.

## 1. Preventing a rare lockup

**File:** `port/display/output.h` (`port_surface_again`). Always on.

- **Problem:** the console froze about once in a hundred battles. After a switch between the small shadow picture and the main picture, the chip sometimes used the small picture's line length with the main picture's address. It reported a write outside memory, and Direct3D's answer to that is to stop. We have only seen this in our own program; whether the original can do it is not known.
- **Change:** after every change of surface, the line lengths and addresses are sent a second time. Our record of what the chip already knows is thrown away as well.
- **Result:** the picture is unchanged. In a test with 100 times as many switches, the game stopped after about 5000 pictures without this and ran 19000 with it. Waiting for the chip before the switch did not help.
- **Limit:** this is a workaround found by testing. The exact fault in the chip is not known. Keep it in every new path that changes the surface.

A second rule: **never send the chip a window rectangle that ends before it begins.** An earlier version could do this, and freezes were traced to it. All code that sets such rectangles has to check.

## 2. Detail settings: shading in 2x2 blocks

**Files:** `port/display/output.h` (`port_phase`, `port_block_set`, `port_holes`), `port/system/frame.c` (`O_dynamic_detail`), `port/menu/display_settings.c`.

The main picture can be treated as one of half the width and height with four samples per pixel. Textures and colours are then worked out once per 2x2 pixels. Depth, stencil and blending still work on every pixel, so edges stay sharp.

The menu setting DETAIL has three choices:

| Choice | What is drawn in blocks |
|---|---|
| FULL (default for players) | Nothing |
| DYNAMIC | Nothing at first. When pictures would come late, up to three steps |
| REDUCED | Always the same phases as step 1 |

- **Step 1:** reflections and their masks, fog, particles, transparent things, and light from moving lamps.
- **Steps 2 and 3:** also glass, decals, highlights, the fog screen and shadows. Small shadows are left out earlier, some large smoke squares fade out, and nearly invisible smoke pixels are dropped.
- **Never in blocks:** wall textures, lightmaps, models, the sky and small ground plants.

**What differs:** this setting changes the picture on purpose. Walls with holes, such as painted trees, return to full shading, because blocks closed their gaps.

**Measured** at 480 lines, frozen moments: transparent things in blocks lowered chip time from 26.25 to 21.06 ms in one picture, and light from lamps in blocks lowered it to 24.85 ms. In a 720-line test at a target of 30 pictures per second, FULL gave 29.4 to 29.5 with 92 to 142 late pictures, and DYNAMIC gave 29.9 with 9 late.

**Fine tuning:** `O_block_phases_step2` and `O_block_phases_step3` say what is drawn in blocks at those steps. `O_block_corrections`, `O_block_depth_bias` and `O_block_sharpness` correct holes, depth and the detail level of textures in blocks.

**Limits:** full window only; split screen is never drawn in blocks. Depth offsets do not work the same way in blocks, so code that uses them must call `port_block_end` first.

## 3. Smoke and other sprites

### Smoke that replaces its depth

**Files:** `port/effects/smoke_depth.h`, `source/render/render_sprite.c`, `source/rasterizer/rasterizer_transparent_geometry.c`. Option `O_smoke_depth`, only while the chip is short of time.

- **Original:** some smoke works out a depth of its own for every pixel, so that it fades softly into nearby things. This is several times as expensive as plain smoke, even where nothing is near.
- **Change:** before drawing, we estimate the nearest scene depth on a grid of 32x32-pixel squares (64 on very wide pictures). It is made from level triangles and from balls and boxes around objects. Where the scene is certainly behind the smoke, the smoke is drawn plainly. Otherwise it is drawn as before. One effect may be drawn in two parts, each limited by window rectangles.
- **Why the result is the same:** where everything lies behind the smoke, replacing the depth changes nothing. In doubt, the old way is used.
- **Measured** at 480 lines, three frozen moments: chip time 43.4 to 33.8, 25.8 to 22.4 and 20.4 to 17.8 ms. The processor needed 0.6 to 1.5 ms more.
- **Limits:** not in split screen, not in blocks, not under film bars. Small effects are not worth it and are left alone. A new kind of thing that writes depth must be added to the grid, or smoke in front of it could look wrong.

### Trimmed squares

**File:** `source/render/render_sprite.c` (`port_trim`). Options `O_trimmed_sprites`, `O_sprites_out_of_view`.

- **Original:** each sprite is drawn as a whole square, and the empty border costs almost as much as the visible part.
- **Change:** each sprite picture is looked at once, and only the visible box is drawn. Sprites that are wholly faded or outside the picture are not drawn.
- **New map:** the boxes are worked out again when another map is loaded.
- **What differs:** the game works out fog per corner. Moving the corners shifts dust in fog by 2 to 4 of 255.
- **Measured** in the battle at 720 lines: trimming 2.2% more pictures per second, leaving out empty sprites 0.5%.

### Building particles in batches

**Files:** `port/effects/batched_particles.h`, `source/render/render_particles.c`. Option `O_batched_particles`.

Particles that face the viewer are built together with the same arithmetic as before, and sorted in the same order. Kinds that do not fit take the old way. Not measured separately.

### Effect groups that follow each other

**File:** `port/effects/effect_runs.h`. Option `O_effect_runs`.

If the next transparent group uses the same effect, only what differs is sent. First-person, camouflaged and skinned groups always take the full way. Not measured separately.

### Dots that add nothing

**File:** `port/effects/black_dots.h`. Option `O_black_dots`.

- **Original:** flashes, sparks and fire are added to what is behind them. Around their middle they are black: such a dot is read, added to and written back unchanged.
- **Change:** a free half of the pixel program makes the sum of the three colours, and the test of the alpha drops the dot if it is 0.
- **Why the result is the same:** a dot is dropped only if every colour it adds is 0.
- **Measured** on the console in the dust of a grenade: 2.6 ms less chip time, no dot different.

### Clouds in a small picture

**File:** `port/effects/cloud_layers.h`. Option `O_cloud_layers`.

Dust close to the player is a few small pictures drawn very large, many on top of each other. With this option they are gathered in a picture of 320x240 and laid over the scene once, but only in squares where the scene lies behind all of them. In dust this saved 5 to 7 ms of chip time on the console. The picture differs by up to about 10 of 255. `O_covered_effects` leaves out squares of soft smoke that the level hides. It is off.

### Smoke the player stands in

**Files:** `source/render/render_sprite.c`, `port/effects/smoke_depth.h`. Option `O_smoke_at_eye`, off by default.

- **Before:** a puff nearer than .08 to the eye, or behind it, counted as "touches everything". One such puff made the whole group be drawn with the depth replaced, over the whole screen: up to 2.6 million dots.
- **Change:** the part of the puff in front of the eye gives its rectangle and its farthest corner, like for any other puff. A puff that lies wholly behind the near plane is left out of the count, because the chip draws nothing of it.
- **1:** only the way of drawing changes. The pause after a picture without gain also ends as soon as much more smoke comes, so `O_cloud_layers` can start some pictures earlier; there the picture differs as it does with that option (3 of 255 seen). Elsewhere no dot and no depth is different in the software chip.
- **2:** such puffs are also gathered in the small picture of `O_cloud_layers`, by the same rules. That is not exact: a few steps of 255.

### Sparks in two stages

**File:** `port/effects/short_tint.h`. Option `O_short_tint`, off by default. Shield sparks turn white where their picture is bright. The original needs three stages of the pixel program for that and one for the fog. The same formula fits in two and the final combiner, and the chip makes twice as many dots per cycle with two. It is rounded in other places: 1 of 255 in most dots that differ, up to 4 where many sparks lie over each other.

### The black border of sparks

**File:** `source/render/render_sprite.c`. Option `O_black_corners`, off by default. `O_trimmed_sprites` cuts the empty border off smoke. This does the same for pictures that are added to the scene, where black adds nothing (DXT1 only, one texel is kept around the rest). Most dots that differ do so by 1 of 255. Where a picture ends in a hard edge the edge can move by a sixteenth of a dot: some thirty dots along it are then drawn or not drawn, with a large difference in each.

### Smoke groups in parts

**File:** `port/effects/sprite_depths.h`. Option `O_sprite_depths`.

- **Before:** soft smoke is looked at in squares of 32x32 dots (`O_smoke_depth`). A square was drawn the expensive way for the whole group as soon as one sprite of it came near the ground there. A few distant puffs that touch the ground made the near ones, which cover most of the picture, just as expensive.
- **Change:** the group is cut into parts of sprites that follow each other. Each part has squares of its own. The order of the sprites stays.
- **Why the result is the same:** in every dot the same sprites are drawn in the same order. The depth is still replaced wherever a sprite may come near something.
- **Measured** on the console at 266 MHz: up to 3.9 ms less chip time in heavy smoke, .16 ms on average over the whole battle, no dot different in frozen pictures.

### Trails out of the picture

**File:** `source/render/render_contrails.c`. Option `O_contrails_out_of_view`. A box around the points of a trail, widened by its largest width, is tested first. Outside the picture the trail keeps its place in the order of see-through things, but no triangles are built.

## 4. Models

### Shorter corner programs

**Files:** `port/chip/short_vertex_programs.h`, `port/chip/short_vertex_programs_more.h` (generated), `source/rasterizer/xbox/rasterizer_xbox_models.c`. Options `O_short_vertex_programs`, `O_parts_under_fog` to `O_no_plain_detail_map`.

- **Original:** a few general corner programs work out lights, reflection, fog and bones even when a model does not need them.
- **Change:** a set of shorter programs. The right one is chosen from the number of lights and bones, and whether there is reflection, a detail texture or fog. Two-sided parts are drawn once and not twice, where the lighting allows it (`O_two_sides_at_once`). Instructions are ordered so that the chip waits less for its own results.
- **Why the result is the same:** a shorter program leaves out only terms that are zero or unused. One exception is known: a simulation of `O_parts_under_fog` (no fog program for parts outside the fog) gave about 500 pixels that differ by up to 15 of 255. No difference was visible on the console at two moments.
- **Measured** at 720 lines: the first set gave 5.2% more pictures per second, chip time 2.2 ms lower and processor time 1.5 ms lower. Later options, each alone: `O_parts_under_fog` 2.0%, `O_two_sides_at_once` 1.3%, `O_no_plain_detail_map` 1.1%, `O_short_model_programs` 0.9%, `O_short_shadow_programs` 0.1%. Better instruction order lowered object time from 7.86 to 7.63 ms at one frozen moment.

### Sending only what changes

**File:** `source/rasterizer/xbox/rasterizer_xbox_models.c`. Options `O_same_part_state`, `O_same_model_state`.

The original sends all state again for each part of a model. We compare with the part before and send the difference. Anything else that draws in between ends this. Processor time for objects fell from 7.2 to 6.0 ms at 720 lines (option `O_same_part_state`).

### Leaving out parts outside the view

**Files:** `source/rasterizer/xbox/rasterizer_xbox_models.c`, `port/models/part_spheres.h`. Option `O_parts_out_of_view`.

The original tests whole objects. We also keep a small box and ball per part and bone, and skip parts that lie outside the view. 2.5% more pictures per second at 720 lines.

### Leaving out hidden models

**File:** `port/models/hidden_models.h`. Option `O_hidden_models`.

- **Original:** models behind walls are drawn, and the chip rejects their pixels.
- **Change:** a model is left out if the collision tree proves that solid matter fills the whole way between a small ball around the eye and a ball around the model. Walls that are sky, invisible, breakable or have holes do not count as cover. If a level section has more than 64 such walls that must be watched, nothing is left out there.
- **Limits:** work per picture is capped, and a model that was not proven hidden is drawn. Shadows, first-person weapons, mirrors, camouflage and other targets are not affected. Transparent parts are still sent, so their order stays the same.
- **Room for every object** (`O_hidden_search`): the table of kept proofs had 256 places, chosen by object number, and two objects could throw each other out in every picture. Now places are given out one by one. In the battle 3 to 7 times fewer nodes of the tree are searched, and more models are left out.
- **Risk:** a wall that is solid but has no drawn surface would hide things wrongly. None is known. If a model vanishes near a wall, try this option first.
- **Measured:** 0.4 ms of chip time in the battle at 480 lines.

### Kept lists and tables

**Files:** `port/chip/corner_lists.c`, `port/chip/kept_programs.h`, `port/chip/corner_places.h`, `port/chip/program_reuse_options.h`, `port/models/shader_motion.h`, `port/models/bone_constants.h`, `port/models/part_look.h`, `port/models/part_look_make.h`, `port/models/part_look_texture.h`, `port/models/model_send_options.h`, `port/models/part_heads.h`. Options `O_corner_lists`, `O_program_reuse`, `O_program_slots`, `O_model_sending`.

- **Corner lists.** The original copies the corner numbers of each part into the push buffer every time. We keep lists of 48 or more numbers in a block of 512 KB and let the chip jump there. The jump back is written just before each use, and a list is reused only after the chip has finished with it. Gain: 35.3 to 36.0 pictures per second at 720 lines, 41.1 to 42.1 at 480.
- **Corner programs** are kept the same way, up to 540 lines only, because this needs 48 KB more. Not measured separately.
- **Other tables:** which parts a model has at each distance, material values, bone matrices, and memory read ahead of use. They hold results that depend only on the loaded map and are rebuilt for a new one. The first of these tables, together with related changes, gave 0.8% at 480 lines.

**Models in groups** (`port/models/model_groups.h`, `O_model_groups`). Looking a model up and drawing it needs about 18 KB of code, more than the processor's first cache of 16 KB holds. Up to 16 models are now looked up first and then drawn in the same order. `O_kept_view`, `O_list_rings` and `O_few_part_looks` leave out needless comparing and reading ahead. The commands to the chip are the same. Not measured separately.

**Risk:** use a plain jump. The chip's own "call and return" commands hang it on the second use.

### Shorter programs and the order of models

- `O_short_full_model_shader` leaves out the stages of the models' pixel program that a part has no use for (no reflection, no detail map, no glow). Value 1 rounded differently in some pixels; value 3 passes one input on as the long program does, and no dot was different. Up to 1.5 ms of chip time where models fill the view.
- `O_model_order` draws near models before far ones. Up to 0.7 ms, no dot different.

### Off by default

- `O_unseen_parts` and `O_model_strips` leave out parts or pieces that seem to add nothing. `O_unseen_parts` was found to hide glowing displays and lights. Do not switch it on.

## 5. The level

### Finding what is visible

**Files:** `source/structures/structure_visibility.c`, `port/world/marked_surfaces.h`, `port/world/scene_savings.h`, `port/collision/cluster_ways.h`, `port/collision/model_boxes.h`. Options `O_scene_savings`, `O_fast_tree_walk`.

- **Original:** from the viewer's cluster it follows every portal, cuts its outline against the view, and tests boxes one plane at a time. It can visit the same place many times.
- **Change:** each portal outline is worked out once per picture. A repeated way that cannot add anything is cut short. Boxes are tested against four planes at once. Surface lists are packed into words of 16 marks, in the memory they already have.
- **Why the result is the same:** the order of the arithmetic is kept, and the surfaces come out in the same ascending order.
- **A repair:** if the side of a portal ran exactly along the line it was cut with, the place of the cut was 0/0. The areas behind that portal could then be missing for a picture. The original makes the same division. Now such a cut is the corner itself. In a test on a PC with 252,003 cameras, 14 had lost surfaces, all in the levels c10 and d40.
- **Measured** at 480 lines: `O_fast_tree_walk` 0.7%; an earlier part of this work 0.3 to 0.4%.
- **Memory:** the original used a whole word per surface for a single mark. Using bits freed about 500 KB.

### Drawing it

**Files:** `source/structures/structure_render.c`, `port/world/kept_triangles.h`. Option `O_kept_triangles`.

Triangles are grouped by material once per picture, and all passes use the result. Up to 540 lines, the groups are also kept from one picture to the next and changed only where visibility changed. Not measured separately.

### Fewer passes and pixels

| Option | Original | Now | Measured at 720 lines |
|---|---|---|---|
| `O_merged_reflection_masks` | A pass of its own for the brightness mask of reflections | Done in the lightmap pass, if nothing reads the mask in between | Not measured separately |
| `O_sky_last` | Sky first, then mostly painted over | Sky after the walls, at the far end of the depth range | Not measured separately |
| `O_no_color_clear` | The picture is always cleared | Not cleared if one particular sky is visible that covers everything | Not measured separately |
| `O_late_clear` | The picture is cleared, then nearly all of it is painted over | Not cleared. What the walls and models have left open is filled after them | 0.3 to 0.7 ms |
| `O_wall_order` | Materials of the level in the order of the map | Near ones first, so that fewer dots are painted twice | 0.1 to 0.3 ms, at best 0.8 |
| `O_flashlight_walls` | The player's flashlight is drawn on every wall in view | Only on walls that its cone reaches | 0.2 to 2.2 ms with the flashlight on |
| `O_film_bars` | Everything is drawn under the black bars of film scenes | Nothing is drawn there | 0.8% |

- `O_wall_order` remembers for every material which triangle was nearest and looks again in every sixteenth picture. The order does not change the picture, except where two walls lie in exactly the same place: one dot was found.
- `O_flashlight_walls` tests the triangles against the cone (`port/world/light_triangles.h`, `port/world/light_shape.h`).
- In split screen `O_sky_last` needs bit 8 of `O_window_savings`.
- `O_no_color_clear` recognizes its sky by name. Skies with gaps, and places without a sky, are cleared as before.
- `O_merged_unlit_masks` joins the reflection mask also on walls that no highlight reaches. About 0.2 ms on the console, and no dot was different where it was compared.
- `O_merged_wall_passes` joins more passes. It is not exact to the pixel, so it is off.

### Reflections on bumpy walls

Three further options are off by default: `O_plain_mirrors` (bump maps that are as good as flat are drawn as flat ones: up to .7 ms, but a glint close by loses its grain, up to 28 steps of 255), `O_lean_mirrors` (the exact direction, but one picture lookup less) and `O_far_mirrors` (the quick way from some distance on). The last two gain in some places and lose in others, or hardly pay.

**Files:** `port/world/gentle_bumps.h`, `port/world/mirror_program.h`, `port/world/lean_mirror_program.h`, `port/world/far_mirrors.h`. Options `O_flat_mirrors`, `O_far_mirrors`, `O_plain_mirrors`, `O_lean_mirrors`.

- **Original:** the chip turns the bump map's direction into that of the reflection in every dot. This is the most expensive way it has to read a picture, twice the price of the next one. In levels with many reflections they take about a third of the chip's time.
- **Change:** the direction, and how it turns with the bump, are worked out in the corners. That is exact on flat walls. The error grows with the square of the slope: about 0.3 degrees at 5, 3 at 15.
- **Where:** for every material three things are looked up in its own pictures: how steep the bumps are, how quickly the mirrored picture changes from one direction to the next, and how bright the reflection is. Together they say how far off the picture could be. With a limit of 520 (hundredths of a step of 255) only materials with no visible difference go the quick way.

### Split screen

Every player's window is a picture of its own, so most work is done two to four times. `O_window_savings` (bits) takes away what was there for no reason:

| Bit | Original | Now |
|---|---|---|
| 1 | Every window begins the same buffer of changing corners (sprites, antennas, flags) again, and the processor waits there until the chip has drawn the window before | A window goes on behind the corners of the one before. The next buffer is only taken when one is full. Each window may still use as many corners as before |
| 2, 4 | (ours) What was kept from picture to picture for the fog and the triangle lists had room for one camera, so four cameras threw each other's answers away | Kept for each window |
| 8 | Sky first, then mostly painted over | `O_sky_last` in each window |
| 16 | With two players or more, the alpha is cleared after each window, and once more for the whole picture | Not cleared. Nothing reads it, and with one player the original does not do it either |
| 32 | (ours) Rectangles of lights and shadows only in a full window | In each window |

**Measured** at 266 MHz with the players turned to six or eight views, all bits off and on in turn, time of a picture:

| Players | Lines | Before | Now | Chip before | Chip now |
|---|---|---|---|---|---|
| 4, Blood Gulch | 720 | 26.7 ms | 22.6 ms | 26.5 ms | 22.5 ms |
| 4, Blood Gulch | 480 | 17.3 ms | 16.9 ms | 13.9 ms | 11.9 ms |
| 2, Blood Gulch | 480 | 16.7 ms | 16.6 ms | 11.6 ms | 9.8 ms |

60 frames per second are 16.7 ms, the least there can be. One player alone needs about 17 ms of the chip at 720 lines.

**Checked:** frozen moments with all bits off and on, read from the console's memory, at 480 and 720 lines, also while firing and with a buffer made so small that it was always full: no dot was different on Blood Gulch.

### Fog on the level

**Files:** `port/world/fog_pass.h`, `source/rasterizer/xbox/rasterizer_xbox_environment_fog.c`. Options `O_fog_by_depth`, `O_fogless_walls`.

- **Original:** fog is a pass over every visible wall, also where there is none.
- **Change:** each group of 32 surfaces has a ball around it. Groups that lie wholly in front of the fog are left out, and the chip is given a nearest depth for the pass. Up to 8 answers are kept with half a unit of room, so small movements need no new work.
- **Why the result is the same:** the fog tables hold zero there. The code reads the tables to check, once for each map, and does nothing special if they look different.
- **Measured:** `O_fog_by_depth` 0.26 ms of chip time at two frozen moments, 480 lines.
- **Limit:** not used in blocks.

### Fog in front of the eye

**File:** `source/rasterizer/xbox/rasterizer_xbox_environment_fog.c`. Option `O_fog_screen_once`.

- **Before:** in the swamp, fog drifts in front of the eye. The original draws it in two passes. Each one draws the walls and the near models once more, to note in the alpha of the picture how much fog lies in front of them. The first pass then lays the fog into that alpha only, and adds black to the picture. The second one clears the alpha, makes it again and lays the fog over the picture.
- **Change:** the first pass draws walls and models, with their depth as before. The second one only lays the fog over the picture.
- **Why the result is the same:** the first pass keeps the nearest surface in every dot, and the second one drew exactly those again. Nothing else reads the alpha between them.
- **Measured** on the console at 266 MHz, at the start of the swamp: 2.5 ms less chip time (20.0 to 17.5 ms), .16 ms less processor time. Averages of frozen pictures differ no more than two of the same setting.

## 6. Lights and shadows

### Drawing only inside a rectangle

**Files:** `port/world/light_rectangle.h`, `source/rasterizer/xbox/rasterizer_xbox_lights.c`, `source/rasterizer/xbox/rasterizer_xbox_shadows.c`. Options `O_light_rectangles`, `O_tight_light_rectangles`.

- **Original:** a light or shadow draws whole triangles of the level, and the chip then rejects all pixels outside its reach.
- **Change:** the chip gets a rectangle around the light's ball or the shadow's box. Above 540 lines, if that covers much of the picture, the triangles are cut to the box to find a tighter one (`O_tight_light_rectangles`). The chip has eight such rectangles, so a shape can be cut into up to eight slices.
- **Why the result is the same:** pixels outside changed nothing. Two pixels are left spare on each side.
- **Measured** at 720 lines: `O_light_rectangles` 2.0%. `O_tight_light_rectangles` together with `O_fogless_walls` 0.8%.
- **Limit:** full window only. Leaving out surfaces, described next, is also off in mirrored views.

### Leaving out surfaces and shadows

**Files:** `port/world/light_job.h`, `port/world/light_shape.h`, `port/world/light_triangles.h`, `source/structures/structure_render.c`, `source/render/render_objects.c`. Options `O_light_triangles`, `O_shadow_model_detail`, `O_rider_shadow_detail` (off).

- Each surface is tested against the light with its plane and a ball. Surfaces that face away or lie out of reach are left out of the list.
- `O_light_lists`: with many lights that test cost the processor more than it saved the chip, since the table of 2048 surfaces was too small and most entries were made anew for every light. With it, words of 32 surfaces are looked at once and kept until the eye has moved far enough that a surface could have turned to it. Only surfaces that could make the rectangle larger, or that are large, are cut to the light. Highlights are listed roughly. The lists hold a few more surfaces than before, never fewer that matter (`port/world/light_lists.h`).
- `O_quick_lists` (`port/world/quick_lists.h`): with 3000 and more surfaces lit, the room of these lists was too small, and all was looked at anew in every picture. Now four surfaces take 40 bytes instead of 80: their places are counted from the middle of their word, and what is lost by that is added to the size of their balls. Three quarters of the table of 2048 surfaces, which is hardly asked any more, are room for them too.
- `O_light_parts` (off): few large surfaces hold most of the dots that a light works out, and a light had one rectangle for everything it reaches. With it, the materials with large surfaces are cut to the light's ball one triangle at a time after the list is made. Those lit from behind or out of reach leave the list, and what is left gets its own rectangles, up to eight (`port/world/light_parts.h`). For highlights it can also use that they lie around the place where a mirror would show the light, wider by twice the steepest slope of the bump map. All this costs the processor, so a material is looked at only if the light can cover enough dots for each of its surfaces and if the last look (one every sixteen pictures) saved enough, and never more than 500 surfaces in one picture.
- Lamp light that only grazes a flat wall is left out as well. A dot could lose one step of 255 by this.
- Objects are drawn into their shadow picture with a coarser model where the shadow picture could not show the difference. A further part of this acts only while the chip is short of time.
- If no visible surface can receive an object's shadow, the shadow picture is not drawn at all.
- Lists of shadows that do not move are kept.

Not measured separately for the current form. The tables take about 100 KB.

### Shorter lists

**Files:** `port/world/shadow_surfaces.h`, `port/simulation/moving_relink.h`, `port/simulation/moving_lamps.h`, `source/objects/object_lights.c`. Options `O_shadow_surfaces`, `O_moving_lights`.

Surfaces near a moving shadow are kept while its object stays in the same place. Lights are listed per cluster once per picture, so an object looks only at lights near it. Not measured separately.

`O_shadow_boxes` (`port/world/shadow_boxes.h`): a list for each object is of little use for those that run, jump or fall. Here the lists belong to boxes in the level, and every small shadow that lies inside of one uses it. The surfaces are then asked for by the balls of `O_quick_lists`, without those that are seen from behind or see-through, on which a shadow never draws. A shadow gets a list of its own only after it has stood still for 10 pictures; until then a few shadow pictures are drawn that nothing receives. The time was only worked out with a model of the processor, not measured on a console.

### Smaller shadow program

**File:** `source/rasterizer/xbox/rasterizer_xbox_shadows.c`. Option `O_short_shadow_shader`. The shadow pass needs two shading steps where it had more. 1.2% at 720 lines.

### Shadow pictures in faster memory places

**File:** `port/display/buffer_placement.h`. Option `O_shadow_placement`, 480 lines only. The shadow picture and its blurred copy lie in different memory banks, so the chip switches less between them. 0.02 to 0.06 ms of chip time.

### Lens flares

**File:** `source/rasterizer/rasterizer_lights.c`. Always on.

- **Original:** it asks the chip how much of each flare is visible, and at the next picture waits until the answer is there.
- **Change:** answers are read one picture later, when they are ready.
- **What differs:** the visibility of a flare is one picture older.
- **Memory:** a table of 262 KB became 16 KB. A level that needs more gets the large table. If there is no memory for it, two flares can share an entry.
- **Room for the answers:** Direct3D fetches a page below 16 MB for every 256 of them when the first is asked for. `port_answers_room` in `source/rasterizer/xbox/rasterizer_xbox_widgets.c` has that done before the flare is drawn. The kernel may move other pages for it, which [large pages](memory-and-disk.md#large-pages-o_large_pages-default-1) allow for. Without memory the flare counts as hidden.
- **New map:** open answers are dropped, so none of the old level reaches the new one.

## 7. Talking to Direct3D and the chip

**Files:** `port/chip/d3d_fast.c`, `port/chip/known_state.h`. Option `O_known_state`, only while the chip is short of time.

- **Original:** the Direct3D library sends constants, viewports and texture states even if they have not changed. Each one makes the chip finish earlier work first.
- **Change:** the most used library functions are replaced. They remember what was sent and leave out repeats.
- **Measured:** 0.10 ms of chip time at two frozen moments, 480 lines.
- **Rule for new code:** anything that sends commands past these functions must call `port_xdk_forget`. If not, a needed command may be left out.

## 8. A third picture buffer at 720 lines

**Files:** `port/display/third_buffer.h`, `source/rasterizer/xbox/rasterizer_xbox_draw_primitives.c`. Options `O_third_buffer`, `O_two_corner_buffers`.

- **Problem:** with two buffers, a picture that is slightly late waits for the next refresh, so 60 drops straight to 30.
- **Change:** a third buffer is taken from texture memory at the start, if there is room. The corners that the processor writes anew for each picture also lie in buffers that take turns. Up to 540 lines there are three of them. From 720 lines on there are only two (`O_two_corner_buffers`), which saves 192 KB for the picture buffer. Two are enough because the processor is then never more than one picture ahead of the chip.
- **Measured:** the same battle went from 32.3 to 38.6 pictures per second at 720 lines, 16:9, 266 MHz, with no tearing. This includes the memory savings that make room for the buffer.
- **Fallback:** without enough memory, the game goes on with two buffers.

## 9. Small things

**Files:** `port/world/unseen_dots.h`, `port/world/unseen_dots_code.h`, `port/hud/visible_part.h`, `source/rasterizer/xbox/rasterizer_xbox_decals.c`, `source/rasterizer/xbox/rasterizer_xbox_dynavobgeom.c`. Option `O_unseen_dots` (one bit for each).

- Pixels of HUD pictures that are fully transparent are dropped early, and wide empty borders are not drawn.
- Sky layers without transparency are not blended.
- Decals outside the view are left out.
- Dots of effects with an alpha of 0 are dropped before blending (`O_effect_alpha_cut`). With coarser shading at step 2 or 3 this goes up to an alpha of 5 of 255.
- Walls without a detail map, or without some of the other maps, read a texture of one colour in the original. We use the colour itself (`O_skip_empty_maps`).
- In the lightmap pass, two of the four textures use the nearest detail level instead of a blend of two (`O_hard_mipmaps`, `O_blended_mipmaps`). All other passes blend as the original does. A visible difference was not noticed, but it was not measured either.
- Pixels of reflection masks that would change nothing are dropped early, and lens flares that are fully faded are not drawn.

Not measured separately. HUD borders are left out in a full window only.

## 10. Particles between pictures

**Files:** `port/effects/particle_update.h`, `port/effects/particle_update_step.h`, `port/effects/wind_batch.h`, `source/effects/particles.c`. Option `O_particle_update`.

These run in the game step, so they must give exactly the same numbers.

- A particle remembers which part of the collision tree it is in, and how far it is from the nearest dividing planes. If a whole step stays inside, with some room to spare, it cannot hit anything, and the collision test is skipped.
- Wind is worked out once per cluster and step.

An earlier set of particle and effect changes gave 0.2% at 480 lines. The rest was not measured separately.

## Rules for changes

1. **Check all levels.** Several faults could not be seen on the level used for tuning: missing glow, wrong background, gaps in trees.
2. **Empty your cache for a new map.** Compare `port_tags_changed`; addresses are used again by the next map. If the data belongs to a level section, watch for a change of section too.
3. **Fall back.** If a table is full or data looks unusual, draw the original way.
4. **Leave the state as the game expects it.** End block shading, window rectangles and depth range changes before other drawing.
5. **Test split screen, mirrors, camouflage, film scenes and first-person weapons.** Most shortcuts are for a full window on the main picture only.
6. **Ask for push buffer room first,** and write less than 0x200 bytes for each request.

## Known limits

- **A wall that is solid but not drawn** would hide the models behind it (`O_hidden_models`). No such place is known. Not every level was searched for one, and multiplayer maps were not looked at.
- **Three small differences are on by default:** dust in fog (2 to 4 of 255, `O_trimmed_sprites`), parts of models outside the fog (up to 15 of 255 in about 500 pixels of one simulated picture, `O_parts_under_fog`) and lens flares whose visibility is one picture old. Grazing lamp light (one step of 255, `O_light_triangles`) comes on top.
- **Split screen, mirrors and multiplayer maps** were followed in the code, not compared picture by picture.
- **At most 16,384 surfaces of the level** are drawn in a picture, as in the original. Only the first part of a30 has views with more, up to about 23,400: far away there can be holes. `O_all_scenery` raises the limit to 24,576. It is off, because such a picture draws up to 7,000 triangles more, and shadows and lamps have less room.

## Only in test builds

The network link, changing options while running, showing the time stamps of each phase, and the benchmark player. A few test options, such as magenta for unpainted spots (`O_test_uncovered_magenta`), are still compiled into the players' build but cannot be switched on there.
