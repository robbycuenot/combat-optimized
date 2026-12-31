# Simulation and timing

This document describes how the game's simulation and its pictures fit together, what was changed in the simulation's code to make it faster, and how to check that a change does not alter the game.

Paths beginning with `port/` are our own code, in `src/port/` of this repository. Paths beginning with `source/` are the decompiled game with our changes, see [Our code and the game's](architecture.md#6-how-our-code-is-included). Options are explained in [options.md](options.md). In the players' build the options keep their defaults, apart from those the display settings change.

Words used here:

- **Step**: one turn of the simulation. There are 30 per second of game time.
- **Picture**: one image on the screen. Up to 60 per second.
- **Pose**: where an object is, how it is turned, and the matrices of its bones.
- **Cluster**: a room or area of a level. Every cluster has lists of the objects in it.
- **Level tree**: the tree of planes that divides a level into solid and open space. Collision tests walk through it.

---

## 1. 60 pictures, 30 steps

### What the original did

The main loop read the controllers, ran the steps that were due, moved the camera and drew. It waited for two refreshes of the screen per turn, so it made 30 pictures per second, one for each step.

### What we do

The main loop runs once per refresh, up to 60 times per second. The simulation still runs 30 steps per second. Usually every second turn of the loop runs a step.

A turn of the loop (`main_loop` in `source/main/main.c`):

1. Read the controllers. Turn the player's view by the elapsed time.
2. Put the exact poses back, if the last picture has not done so (`port_after_drawing`).
3. Run the steps that are due (`game_time_update` in `source/game/game_time.c`). Before each step the poses are kept (`port_before_tick`).
4. Move all objects between the kept and the present pose (`port_between_ticks`).
5. Advance what has always followed real time, not steps: particles, trails, sounds, camera.
6. If a checkpoint is wanted, first put the exact poses back.
7. Draw. Put the exact poses back.

The simulation never sees an in-between pose. Neither does a checkpoint.

### The pictures between two steps (`port/display/interpolation.h`)

A picture shows the world a little in the past: between the last two steps. How far is worked out from the time that is left over after the last step. At a steady 60, one picture lies halfway and the next exactly on the step. The price is that moving things are shown up to one step (33 ms) late. The direction of the player's view does not wait: it follows the controller in every picture.

What is mixed:

- Position and the centre of the bounding sphere: in a straight line.
- Directions: in a straight line, then made length 1 again. If a direction has turned by more than about 73 degrees, the new one is used at once.
- Bones: each one the same way. They are only worked out for objects whose bones somebody asks for while the picture is made (`port/simulation/bones_on_demand.h`).
- The weapon in the player's hands: its bones are mixed by a function of its own (`port_gun_pose` in `source/interface/first_person_weapons.c`), for each player. Its sway is still worked out once per step.

What is not mixed:

- Scenery, because it does not move.
- An object that has moved by more than 5 units in a step. It counts as put somewhere else.
- An object that got another parent in this step (a character entering a vehicle). Only its centre is mixed.
- Objects beyond the room there is: 512 objects or 96 KB of bones. They are drawn where the last step put them.

The kept poses are dropped when a level starts, when a checkpoint is loaded and when the game's time does not go on by exactly one.

The mixing changes memory of the game for the time of a picture. Two tables of poses change places each step, so that a pose is copied only once.

**Option:** `O_draw_60`. The player's choice of 30 pictures turns it off. The main loop then runs 30 times per second and nothing is mixed.

**15 and 20 pictures per second:** `O_slow_rate`. The loop waits for 4 or 3 refreshes (at 1080 lines 2 of the 30). The game keeps its 30 steps: at 15 every picture has two, at 20 one or two in turn, and every second picture is mixed halfway as at 60. For places where 30 cannot be held, an even slower rate looks steadier than a changing one. The controls answer later.

**Memory:** two tables of 96 KB, 40 KB for mixed bones, and about 60 KB of lists.

### The clock

The original counted refreshes of the screen and took 60 per second for granted. A screen mode with 30 refreshes would have run the game at double speed. `port_refresh_measure` (`port/system/frame.c`) compares the refreshes with the processor's clock and settles on 60 or 30. `main_update_time` uses that number.

The original also kept the number of steps of the last turn when a turn had no step. With one step per turn this did not matter. Now it is set to 0, otherwise timers on the screen would count some steps twice.

### Counters per turn of the loop

Some things in the original are counted once per turn of the main loop, not per step or per second. At 60 pictures they would run twice as fast. These are now counted in time:

- how long the button must be held to exchange a weapon,
- the tests that must pass before an automatic checkpoint,
- the levelling of the view while walking, and the limits of looking up and down that change with it.

A turn of the loop counts as the part of 1/30 s that has gone by, and never as more than one. Measured on the console: 29.9 counts per second at 60 pictures and 30.0 at 30. Files: `source/game/player_control.c`, `source/main/main.c`.

### Sounds

The sound manager can be made to skip a picture without a step (option `O_sound_manager_30`, off by default). `O_sound_turns` does it in another way: the manager works in every second picture, as often as the original at 30. At 60, changes of pitch and the fading at a pause run twice as fast as in the original; `O_sound_turns` 2 corrects that. It acts only with 60 pictures as the target, and is off until it has been judged by ear.

Which recording is played, and at which pitch, is chance. These random numbers come from the row that also moves particles, never from the row of the game step. `O_sound_own_random` (off) gives the sounds a row of their own.

### Known limits

- An object that is moved by less than 5 units in one step, by a script or a teleporter, is drawn once halfway. It looks like a quick slide for one picture. In a film scene this can show an actor between two places in the first picture after a cut. No such place has been reported.
- In system link a console that has to wait for the other shows moving things standing still. They do not jump back.
- Two harmless things are still counted per turn of the loop: how long after the start of a level the pause menu is refused, and how long a line of text for developers stays.

---

## 2. Is it still the same game?

There are two different questions.

### The same as the original program?

The rules, the order of all updates, the tables and the use of random numbers are the original's. The errors of the original were left in.

The numbers are **not** the same to the last bit. The original's compiler did float arithmetic in the processor's x87 unit with 53 bits and rounded to 24 bits when a value was stored. Our compiler uses the SSE unit, which rounds after every operation. A count of the instructions shows it: the original has 16,603 x87 loads and 25 SSE moves, our build 2,740 and 48,689. In a test with a million random vectors, a dot product came out different in its last bit in 44 % of the cases.

Such differences grow. The same inputs will after a while lead to another run of the same battle, as two attempts by a player do. No rule or probability changes.

This matters in one place: **system link**. There each console runs the whole simulation, and the server compares random seeds with its clients. If they differ, the match is ended. A match between this program and the original could therefore fall out of step; nobody has tried it yet. The version number that the consoles exchange is still the original's, so they do see each other and can start a match. All consoles should run the same version of this program. No system link match has been tested at all.

### The same as before a change?

This is what every optimization of the simulation was checked for, and here the demand is: every bit.

**The offline check.** The memory of a running console was frozen in the middle of a battle on level b30, at several moments. A program on a PC loads such an image and runs the game's own code in it: 12 steps with 24 pictures. Then it runs the changed code from the same image. Compared are the state of the game, all commands to the graphics chip, and all 64 MB of memory. Expected differences are only the memory of the changed code itself and some unused halves of 16-bit values.

**Long runs.** In test builds a benchmark plays the same battle again and again: a program steers the player, the time per picture is fixed, and the random numbers are set anew before each step. After each step a sum over the places, health and shields of all objects is noted (`port_state_sum`). Two runs must give the same sums.

**Traps.** Several files have a test macro that does the work twice, the old way and the new, and stops the program at the first difference. They are listed in [testing.md](testing.md#offline-checks).

**What this does not show:**

- The old side of the comparison is our own first build, not the original program.
- The frozen images are all from one battle on one level.
- The main loop and the controllers are not part of the frozen run.

### Rules for changes

- Keep the order of additions and multiplications. `a + b + c` and `a + (b + c)` are different numbers. The compiler is told not to reorder or fuse them (`-ffp-contract=off`, no fast-math).
- Minus zero is not zero. `x + 0` turns minus zero into plus zero. The fast ways leave such cases to the original way.
- Comparisons must treat "not a number" as before: `!(a < b)` is not `a >= b`.
- Never add, remove or reorder a use of the shared random numbers (`get_global_random_seed_address`). Effects have a second seed that may differ.
- Keep the order of lists. The first of two equal hits wins.
- The game's state is one block of memory that is written to a checkpoint and read back. Whatever is remembered outside of it must be dropped when `port_state_loaded` changes (`source/memory/data.c`; it is counted up for each new level and before and after each load). Whatever is remembered about the level's geometry must notice when another part of the level is loaded.
- Objects move in memory. Remember an index with its identifier, not an address.

---

## 3. Optimizations

Most gains were not measured one by one. The whole program reached 56.4 pictures per second in the fixed benchmark battle on level b30 at 854x480 with the graphics chip at 266 MHz (an earlier build; processor 15.24 ms and graphics chip 14.86 ms per picture). Where no number is given below, the gain was **not measured separately**.

A cache miss costs this processor more than a hundred cycles. Most of the changes read less memory, or ask for it early.

### 3.1 Collision with the level

**Compact tree** (`port/collision/fast_walk.h`, `source/physics/collision_bsp.c`; option `O_fast_tree_walk`). The original stored planes and nodes in separate tables, two reads per step down the tree. A table with both side by side is made when a part of the level is loaded. The planes and the order of the tests are the same.

**Where to start** (`port/collision/start_node.h`; `O_start_nodes`). Every test began at the root of the tree, though the first ten or twenty planes answer the same for everything in one place. For cubes of 1, 4 and 16 units a table of 1,024 entries remembers the deepest node that everything in the cube reaches without touching a plane. Nothing happens at the nodes that are skipped. The table is keyed on the level's addresses and sizes.

**Points and particles** (`port/collision/point_starts.h`; `O_point_starts`). Where is this point in the level? This question starts at the same kept nodes. There is also room for more kinds of particles, so their data is prepared less often.

**Surfaces that are too far away** (`port/collision/surface_spheres.h`). A sphere was tested with all edges of each surface it came to; nine of ten were nowhere near. Now a sphere around each surface is asked first. It is .05 units larger than needed, so rounding cannot matter. Thin, tiny or oddly shaped surfaces always get the full test.

**The ground under characters** (`port/collision/kept_ground_tree.h`; `O_kept_ground_tree`, `O_surface_spheres`). Each walking character asks for the surfaces around its feet in every step. For 32 characters a small copy of the tree around them is kept, for a sphere .35 units larger. It is used until the character leaves that sphere. Whether a breakable surface is broken is always looked up anew. `O_lean_ground` packs these copies closer. Before, a quarter of them did not fit at the first try, and some never did.

**Characters that stand still** (`port/collision/kept_ground_answers.h`; `O_kept_ground_answers`). For them the answer itself is kept, together with the distance the character may move before any of the comparisons could turn out differently. Not used near breakable surfaces.

**A crowd** (`port/collision/crowd_ground.h`; `O_crowd_ground`, off). In the largest battles about 50 characters ask in every step, and the small trees of 26 to 32 of them fill the room. Then each new tree throws out one that is needed again in the next step. With this option there are 64 places for answers and trees. The trees lie in a ring, a new one over the oldest, and nothing is moved. If the oldest is still in use, no tree is made and the level itself is asked. A tree is only made for a character that moves. For one that asks the same twice, the answer is kept, also near breakable surfaces: all answers are dropped when one breaks.

### 3.2 Collision with objects

**Bounding spheres side by side** (`port/collision/packed_spheres.h`; `O_packed_spheres`). To test a line or a sphere, the game followed the list of each cluster and read three or four places in memory per object. About 3,700 objects are asked per step in the battle, and some 60 are near enough. Now the spheres of a cluster's objects lie together, in groups of four, and four are tested at once with the same sums. Objects that pass are handled as before, in the order of the list. The groups follow every change of the lists. They are made anew after a load or a new level. While poses are mixed for a picture they are not used, because the objects then have other spheres. If the 320 groups do not suffice, the lists are followed as before, again four at a time (`port/collision/near_objects.h`).

**Passing over what is far away** (`port/collision/near_briefs.h`; `O_near_briefs`, off). In a large hall a cluster has 30 such groups, nearly all of them scenery far away. Each group is kept once more in 20 bytes: places in eighths of a unit, of which the last 8 bits are kept, and radii rounded up. Groups with nothing near by these numbers are passed over. The others are tested with the real spheres, so answers and order do not change.

**Portals.** `sphere_intersects_cluster_portal` (`source/structures/structures.c`) tests first what needs no other memory, and projects the corners of an opening only as far as needed.

**Explosions** (`source/objects/damage.c`). Four rays are cast to see whether an explosion reaches an object. They were cast even if the object could not be hurt, and all four even if the first got through. Neither is needed for the answer.

### 3.3 Characters' minds (`source/ai`)

**Lines of sight** (`port/simulation/line_of_sight.h`; `O_line_of_sight`, `O_packed_sight_spheres`). Here only matters whether something is in the way and how far, not what. So the search stops early, and it uses the groups of spheres above. It is only used while characters think or a picture's sounds are made, when nothing moves. The original also asked for the fog at that place; that function always answers 0.

**Several lines at once** (`port/simulation/sight_bundle.h`, `port/collision/sight_bundle.h`; `O_sight_bundle`, off). To see whether a character sees the player the game draws four lines close together. One walk down the level's tree follows all four, a little wider than they are. If it meets nothing solid, all four are free. Otherwise they are drawn one by one as before.

**Looking around** (`port/simulation/scenery_tail.h`; `O_scenery_tail`). Once per step one character looks through all objects it might see, some 370. Nine of ten are scenery, for which nothing is done. New objects go to the front of a list, so the scenery forms its end. The place where it begins is remembered for each list, until such an object leaves a list or something is attached to one.

**Finding a way** (`source/ai/path.c`; `O_short_path_search`). A search without a destination visited every surface in reach, about 150, and afterwards was asked for a few distances, mostly near ones. Now it goes on only until the surface asked for has been visited. A visited surface is final, so the answer is the same. Neighbours that are finished already are left out. The original also cleared 57 KB before each search; only what is read is cleared.

**A place to fight from** (`port/simulation/lazy_firing_positions.h`; `O_lazy_positions`, off). About once per step a character looks for a better place. All places near it were given a worth that also depends on how long the way there is, so the search for ways went on until the farthest place had been reached, over 400 surfaces and more. But a way is never shorter than the straight line. So the worth a place can have at most is known without a search. The place that could be the best is looked at first, and the search only goes on while that place stays ahead of the others. The chosen place, and the random numbers, are the same. If two places are equally good, or none is in reach, everything is done as before.

**Rays along the ground** (`port/collision/flat_rays.h`; `O_flat_rays`). A search for a way around an obstacle casts up to 2,800 short rays over the same few dozen surfaces, all in one step. What a ray needs of a surface is now kept side by side, and four edges are tested at once with the same sums. Unclear cases go the original way.

**Heads and middles** (`port/simulation/unit_spots.h`; `O_unit_spots`). Every character asks in every step where the others' heads and bodies are. The marker was looked up by its name each time, and whole matrices were multiplied for one position. The place on the bone is now kept for each kind of character.

**Smaller things.** The weapon of a character is looked up once instead of several times. Some cosines are only worked out when they are used.

### 3.4 Objects

**Lists of active objects** (`port/simulation/object_bits.h`). The original went through all places of the table of objects several times per step. Sets of bits now tell which ones are active, in the same order.

**Resting scenery** (`port_resting` in `source/objects/objects.c`, `port/simulation/still_scenery.h`; `O_still_objects`). About 280 pieces of scenery are most of the active objects in an open level, and their update changes nothing. If a full update has left a piece exactly as it was, it is passed over from then on. The values that other parts of the game may change, damage and animation, are read each step. With `O_unread_scenery` they are not: the places that write them (`damage.c`, `scenery.c`) wake the piece up. Trees that sway only get their bones.

**Things on the ground** (`port/simulation/resting_objects.h`). The bones of a weapon that lies still are not placed again when position and directions have the same bits as before.

**Placing bones** (`port/simulation/object_bones.h`). The same sums in the same order, but kept in registers instead of being written to memory between two matrices. Mirrored objects, scaled parents and minus zeros go the original way.

**Leaving a list** (`port/simulation/object_list_links.h`). To take an object out of a cluster's list, the list was followed from its start. Now the one before it is remembered. This is only a hint and is checked before use.

**Deleting an object** (`objects_fix_for_deleted_object`). All objects were told of it. Only units and projectiles do anything with it, so only they are asked.

**Lights on moving objects** (`port/simulation/moving_relink.h`, `port/simulation/moving_lamps.h`; `O_moving_lights`). A light was taken out of all lists and put back each step. The clusters around it are now kept until it has moved .25 units, and the entries are renewed in place. Where the light sits on its object is remembered, so the marker is not looked up by name each time.
- `O_late_poses` (`port/display/interpolation.h`): between two steps the picture needs the bones of the step before. They used to be copied for all objects at the start of a step. Now an object is only marked, and `port_pose_moves` copies its bones just before the step writes over them: at that moment they are in the cache anyway, and bones nobody writes are never copied.
- `O_crowd_lights` (`port/simulation/moving_relink.h`): in a crowd over 160 lights hang on moving objects. The table of what lies near them had 160 places, so every light threw out another one and all were worked out anew in each step. Now there are 384 places, and a light used in this step or the last keeps its own.

**Many characters at once** (`O_many_bodies`, off). With fifty characters in a fight, everything about one of them has left the cache by its next update.

- `port/simulation/object_ahead.h`, `port/simulation/trickle.h`: definitions, functions and bones are fetched before they are needed, and the next character is fetched a line at a time from loops that calculate much.
- `port/simulation/object_relink.h`: characters and projectiles are taken off the map and put back each step. Their entries are now renewed in place, as for lights.
- Two small tables (the order of a model's bones, the place of the head) had one place for each address, so two models could throw each other out again and again. They now look for the next free place.

### 3.5 Characters' bodies and animation

**Unpacking and blending rotations** (`port/simulation/unpack_rotations.h`, `source/models/model_animations.c`). Rotations are stored as four 16-bit numbers. Whole rotations are converted at once, with the same single multiplication.

**Angles of a direction** (`port/simulation/kept_angles.h`). Two arc tangents and a root, some 300 cycles, and the same few directions are asked again and again. The last 64 answers are kept, keyed on all bits of the direction. Nothing has to be forgotten.

**Falling bodies** (`source/units/biped_limp_noodle.c`). Bones that have not changed are not worked out again.
- `O_limp_packs` (`port/collision/limp_packs.h`): a body that falls limp moves each bone several times per step, and each move was tested against every ball, rod and plate around the body. The numbers that rule out a touch now lie side by side and are worked out four at a time, in the same order as before, so with the same last bit. What is left goes through the old functions.

### 3.6 Aiming help (`source/game/aim_assist.c`, `port/simulation/aim_targets.h`; `O_aim_targets`)

In every picture the game searched all clusters in the direction of the view for a target, through hundreds of objects. Only a character can be a target. So the characters of the level are asked first, with the same tests. Mostly none passes, and that is the end of it. Otherwise it is checked whether the original search would have come to the target. With more than 32 targets the original search runs.

### 3.7 Scripts (`source/hs/hs_runtime.c`)

Each step looked at every script of the level, though most are asleep. The time each one wakes is now kept in one short table. Everything that wakes a script or puts it to sleep clears its entry. The order in which scripts run is unchanged.
- `O_script_sweep` (`source/hs/hs.c`): every 16th step the game looks through all script nodes of the level for ones to free, 2 to 3 ms in that one step. Nothing can have changed when no node was made or freed since the last sweep, and then it is left out.

### 3.8 Numbers

- **Very small numbers** (`source/items/items.c`). The spin of a thing on the ground is multiplied by 0.9 each step. After minutes it becomes so small that 0.9 times the number is rounded back to the same number, for ever, and each such multiplication takes about 150 cycles. This state is recognized, and the result it always has is written directly.
- **Whole and fractional part** (`source/math/periodic_functions.c`, `source/math/real_math.h`). A subtraction instead of a call of `fmod`, and the compiler's own conversion instead of inline assembly. For negative whole numbers the fraction can be plus zero instead of minus zero; both are used in the same way afterwards.
- **An unset variable** (`port_unset_vector`). The characters' emotions use a vector the original never sets. In play it is left as it is. In the benchmark it is cleared, so that two runs are equal.

### 3.9 Less memory

**Updates of a network game** (`source/game/player_queues_new.c`). The original keeps room for 128 updates of all players. A game on one console is never more than 7 ahead, so there is room for 32. When a network game starts, 50 KB are asked for and all 128 are there. If that memory is missing at the start, it is asked for again when more than 32 are needed. Only if it is still missing then would an update be lost.

---

## 4. Only in test builds

- The program that steers the player (`port/test/benchmark_player.h`) and the fixed random numbers of the benchmark.
- The fixed time per picture (`O_test_fixed_step`).
- Commands and values over the network, lines of script, giving objects to the player.
- The traps named in section 2.

The code of some options is also in the players' build, but nothing there can turn them on.

## 5. Files

| Subject | Files |
|---|---|
| Steps and pictures | `port/display/interpolation.h`, `port/simulation/bones_on_demand.h`, `source/game/game_time.c`, `source/main/main.c`, `source/interface/first_person_weapons.c`, `port/system/frame.c` |
| Level collision | `port/collision/fast_walk.h`, `port/collision/start_node.h`, `port/collision/surface_spheres.h`, `port/collision/kept_ground_tree.h`, `port/collision/kept_ground_answers.h`, `port/collision/point_starts.h`, `port/collision/flat_rays.h`, `source/physics/collision_bsp.c` |
| Object collision | `port/collision/packed_spheres.h`, `port/collision/near_objects.h`, `port/collision/limp_packs.h`, `source/physics/collisions.c`, `source/structures/cluster_partitions.c` |
| Minds | `port/simulation/line_of_sight.h`, `port/simulation/unit_spots.h`, `port/simulation/scenery_tail.h`, `source/ai/ai.c`, `source/ai/path.c`, `source/ai/actor_perception.c` |
| Objects | `port/simulation/object_bits.h`, `port/simulation/object_bones.h`, `port/simulation/object_list_links.h`, `port/simulation/resting_objects.h`, `port/simulation/moving_relink.h`, `port/simulation/moving_lamps.h`, `port/simulation/still_scenery.h`, `source/objects/objects.c`, `source/objects/object_lights.c` |
| Bodies | `port/simulation/kept_angles.h`, `port/simulation/unpack_rotations.h`, `source/units/biped_limp_noodle.c`, `source/units/bipeds.c`, `source/models/model_animations.c` |
| Aiming | `port/simulation/aim_targets.h`, `source/game/aim_assist.c` |
| Scripts | `source/hs/hs_runtime.c`, `source/hs/hs.c` |
| Loading and dropping of remembered values | `source/memory/data.c`, `source/saved games/game_state.c` |
