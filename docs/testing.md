# Testing

What there is to check a change with, and what to run. Everything so far was run on one console.

## The test build

    TEST=1 PORT_IP=a,b,c,d ./build.sh path/to/default.xbe

`PORT_IP` is the address the console shall use for the debug link, with commas. Without it the link has no address. **Never give a test build to anyone**: whoever is in the same network can read and write the console's memory.

It has, beyond the player build: the debug link, options that can be changed while the game runs, the benchmark player, and more lines in the frame counter. It starts with other settings (720 lines, faster clock).

## The debug link

It is in `port/system/frame.c`: plain UDP on port 9111. The console answers whoever sent the last packet. A packet is a letter, followed by numbers in decimal or with 0x:

| Letter | What it does |
|---|---|
| `s` number value | sets an option; the number is its place in `enum port_option` |
| `l` | sends the log since the start |
| `r` address bytes | reads memory |
| `d` address bytes | the same, up to 1024 bytes, with the address in the answer |
| `w` address value | writes one word |
| `f` 1 or 0 | the game stands still between two pictures and only answers, so that all memory can be read as it was at one moment; or goes on |
| `x` line | runs a line of the game's script language before the next step |
| `R`, `T` | read memory and the clock even while the game hangs: they are answered in the network interrupt |

The programs that we use on the PC side are not in this repository.

## The benchmark

A program steers the player through a battle on level b30 (`port/test/benchmark_player.h`). With these options every run is the same:

| Option | What it does |
|---|---|
| `O_test_player` | the program plays |
| `O_test_benchmark` | sets the random numbers anew before each step and clears a variable the original never sets |
| `O_test_fixed_step` | every picture is the same length of game time, however long it took |
| `O_test_saved_state` | keeps (1) or loads (2) the state of the battle |

After each step a sum over the places, health and shields of all objects is noted (`port_state_sum`). Two builds that should play the same game must give the same sums.

When comparing speed:

- Compare pictures per second over the whole run, not single pictures. Runs of the same build differ by about .3 pictures per second.
- Compare builds with the same settings and the same clock.
- The benchmark shows late pictures at once and has tearing. The game never does (`O_present_at_once`).
- **Frozen moments** are better for small differences in chip time: with the game's speed set to 0 (`w`, field `speed` of `game_time_globals`) the same picture is drawn hundreds of times.

## Offline checks

Much was checked on a PC. The memory of a running console was saved in the middle of a battle. A program loads that image, runs the game's own compiled code in it, and compares the state of the game, the commands to the chip and all of the memory before and after a change. The image holds game data, so neither it nor the program is in this repository. What is in the source are the macros for it. They are given to the compiler with `-D`.

**Traps.** They do the work the old way too, and stop the program at the first difference:

| Macro | What is compared | File |
|---|---|---|
| `NEARBY_CHECK` | kept ground and packed balls with a new search | `port/collision/kept_ground_tree.h`, `port/collision/packed_spheres.h`, `source/physics/collision_bsp.c` |
| `CROWD_CHECK` | kept ground of a crowd (`O_crowd_ground`) with a new search | `port/collision/crowd_ground.h`, `source/physics/collision_bsp.c` |
| `BRIEF_CHECK` | groups of objects passed over (`O_near_briefs`) with their real spheres | `port/collision/near_briefs.h` |
| `STILL_TEST` | scenery that is passed over must not have changed | `port/simulation/still_scenery.h` |
| `UNREAD_CHECK` | the same for scenery that is not even read (`O_unread_scenery`) | `port/simulation/still_scenery.h` |
| `MOVING_TEST` | clusters kept for a moving light with a new look | `port/simulation/moving_relink.h` |
| `PARTICLE_STEP_CHECK` | particles that skip the collision test are tested after all | `port/effects/particle_update_step.h` |
| `PORT_SAME` | the short way of the aiming help with the original search | `source/game/aim_assist.c` |

**For older images.** These switch something on without its option, because the frozen game's list of options is shorter: `NEARBY_FORCE`, `MOVING_FORCE`, `PARTICLE_STEP_FORCE`, `SIGHT_CHECK`, `SEARCH_CHECK`, `SMOKE_FORCE`, `TEXMEM_TEST`, `SLIM_TEST`. `TEXMEM_TEST` also needs numbers for `TEXMEM_MAIN`, `TEXMEM_SLIM` and `TEXMEM_GAP`, see `port/test/texture_pieces_test.h`.

**Others:**

| Macro | What it does |
|---|---|
| `PORT_OFFCHECK`, `LAMP_OFFCHECK` | leave out calls that do not exist in the frozen game |
| `HIDDEN_CHECK` | hidden models without a limit on the work for each picture |
| `SMOKE_FLIP` | gives another answer every time, to try both ways of drawing smoke |
| `CLOUD_LONG_WAY` | gathered effects (`O_cloud_layers`) set every state for every group |
| `AIM_TEST` | counts what the aiming help does |
| `WAIT_LOG_LOANTEST` | how often there is room for a checkpoint's copies |
| `COLD_PAGES_UNIT`, `STALL_UNIT` | compile only the part that can run alone on a PC |
| `SIM` | for `build.py`: keeps the sound code apart, so that it can be replaced |

**On the console**, in a test build:

| Macro | What it does |
|---|---|
| `PORT_BALLAST` | takes that many bytes of memory, to see how the game behaves with less |

What the offline checks do not show: the comparison is with our own first build, not with the original program. The images are all from one battle on one level. The main loop and the controllers are not part of the run.

## The patcher

    node patcher/test.js patcher/patch-data.js path/to/default.xbe work/out/combat-optimized.xbe

It tries the right file, a patched one, a changed one, one that is no XBE, damaged patch data and a wrong result. See [The patcher](build-and-patcher.md#the-patcher).

## What to run

| Change | Checks |
|---|---|
| Names, comments, moved files | the program must be the same: [Same program](build-and-patcher.md#same-program) |
| Simulation | the trap for that part, if there is one; the sums of the benchmark; another level than b30 |
| Drawing | pictures with the option on and off, stopped at the same moment, **on all ten campaign levels**; then split screen, mirrors, camouflage, film scenes and first-person weapons |
| Memory | every level at 720 lines, with a look at the smallest free memory; `PORT_BALLAST` |
| Disk, checkpoints | saving and going back many times; a level copy with the cache empty; leaving while a copy runs |
| Display modes | every size and shape, with and without the modes of Project Stellar |
| Build scripts | a build from an empty work folder |

Before a release, all of these with the **player build**, and also:

1. All ten levels load at 480, 540 and 720 lines, one after the other without a restart.
2. At least half an hour of the benchmark in the test build of the same source.
3. A first start: no `E:\combat-optimized` and no `E:\halo-display.cfg`.
4. The chip at its original speed, the default.
5. The patcher's test, and a search of the program for private data.

Not tested so far, and worth a report: another console, an original hard drive, a console without Project Stellar, system link, multiplayer maps other than Blood Gulch.
