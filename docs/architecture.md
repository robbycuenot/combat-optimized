# Architecture

How the program is put together, for somebody who wants to change it.

## 1. The parts

| Part | Where it comes from |
|---|---|
| The game's own code | the decompilation, compiled anew with our changes |
| Our code | `src/port` |
| Libraries: Direct3D, sound, network, Bink (films), Dolby | stay as they are in the player's `default.xbe`, at their old addresses |
| C library | from nxdk; the busiest functions are ours, in `port/system/fast_libc.c` |
| Maps, films, sounds | the player's copy; no file of it is changed |

`build/build.py` compiles the first two parts into one program that begins at address 0x3C0000. Calls into the libraries go to fixed addresses, listed in `build/libsyms.json`. `build/mkxbe.py` then takes the player's file, removes the old game code and adds the new.

`mkxbe.py` also changes the libraries in a few places. The table `port_xdk_hooks` at the end of `port/chip/d3d_fast.c` lists the functions that are replaced: 14 of Direct3D and 3 of the sound library. A jump to our version is written at the start of each. The other places are listed in [What `mkxbe.py` does](build-and-patcher.md#what-mkxbepy-does).

The program is tied to the addresses of one build of the game, 01.10.12.2276. All three North American printings of the disc hold it. That is why only they are supported.

## 2. One picture from start to end

The simulation runs 30 steps a second. The main loop (`source/main/main.c`) runs once for each picture, up to 60 times a second.

1. **Controllers** are read, and the view turns by the time that has gone by.
2. **Steps** that are due are run, usually one in every second turn. The poses of all objects before the step are kept (`port/display/interpolation.h`).
3. **Between two steps:** all objects are moved to where they are at the time of this picture.
4. **Particles, sounds and camera** move on in real time.
5. **What is visible** is worked out: the level's surfaces and the objects.
6. **Drawing.** The processor writes commands for the graphics chip. The work is divided into phases, `enum port_phase` in `port/system/port.h`: sky, objects, wall lighting, shadows, lights, decals, wall textures, reflections, fog, particles, transparent things, HUD, menus. `port_phase` is called at the start of each. It notes the time and decides whether the phase is shaded in blocks.
7. **The exact poses are put back.**
8. **The end of the picture** (`port/system/frame.c`): the counter is drawn, the times from the chip are read, dynamic detail and the savings that cost processor time are decided for the next picture, and the clock and temperature are looked after.
9. **Showing it.** The chip draws while the processor already works on the next picture. The processor is never more than one picture ahead (`O_gpu_lead`). With three screen buffers the chip can go on while a finished picture waits for the screen.

More: [Simulation and timing](simulation-and-timing.md), [Showing the picture](display.md#3-showing-the-picture).

## 3. One level load from start to end

1. **Copy.** If the level is not in the hard disk's cache, it is unpacked to there while the loading screen runs. [Details](memory-and-disk.md#copying-a-level-to-the-cache-always-on)
2. **Read.** The level's data goes into the level block. `port_tags_changed` is counted up; everything that remembers something about the map compares it.
3. **Make smaller.** Model corners are packed to 24 bytes, and models that never appear are left out (`port/models/slim_corners_pack.h`). The collision data of each section is packed when the section is read (`port/collision/packed_bsp_load.h`).
4. **Give the rest to textures.** The room that this frees becomes further pieces of the texture cache (`port/memory/texture_pieces.h`).
5. **Start.** The state of the game is set up. `port_state_loaded` is counted up; everything that remembers something about the game's state compares it.

When the player walks into another section of the level, steps 2 to 4 are repeated for that section only. A checkpoint that is loaded counts up `port_state_loaded` as well.

## 4. Memory

The console has 64 MB for everything.

| Block | Size | Address |
|---|---|---|
| Libraries and program | the size of the program | from 0x10000 |
| Game state, all that a checkpoint holds | 3,348 KB | fixed, 0x80061000 |
| Level block: data of the level, and one section at its end | 22 MB | fixed, 0x803A6000 |
| Sound cache | 4 MB | anywhere |
| Picture buffers | see below | anywhere |
| Texture cache | what is left, plus pieces of the level block | anywhere |

| Mode | One screen buffer | Screen buffers | Depth buffer |
|---|---|---|---|
| 854x480 | 1,680 KB | 3 | about the same as one screen buffer |
| 960x540 | 2,176 KB | 3 | about the same |
| 1280x720 | 3,600 KB | 3 if there is room, otherwise 2 | about the same |

The two fixed blocks are taken before Direct3D starts, so that nothing can be in their place. At 720 lines a few hundred KB are left free in play. More: [Memory, disk and sound](memory-and-disk.md).

## 5. Threads

| Thread | What it does | Where |
|---|---|---|
| Game | everything not named below: simulation, drawing, menus | `source/main/main.c` |
| Level copy | unpacks a level to the hard disk's cache | `source/cache/cache_files_decompress_windows.c` |
| Reading | carries out the game's requests for data from the disk | `source/cache/cache_files_windows.c` |
| Background writer | writes checkpoints and lines of the log | `port/disk/checkpoint.h` |
| First start | draws the logo and makes the film, only while needed | `port/menu/first_start.c` |
| Film reader | reads the enhanced intro film ahead, only while it plays | `port/film/film_play.c` |

The libraries for films and sound have threads of their own.

Rules:

- Only the game's thread may call Direct3D, read or change the state of the game, or use the sine and cosine of `port/system/fast_libc.c`.
- Before the state of the game is read back or cleared, `port_stall_finish` must have waited for the background writer.
- The game's thread spins while it waits for the screen. A thread of lower priority only gets time where the main loop sleeps.

## 6. How our code is included

There are two kinds of files in `src/port`:

- **`.c` files** are compiled alone. They hold what does not depend on the game's own types: the chip, the C library, the log, the film.
- **Most `.h` files are parts of one source file of the game.** They use its static functions and variables and are included at one place in it. They are not meant to be included anywhere else. This keeps the changes inside the game's files small and lets the compiler see both together.

A few headers are shared:

| File | What it holds |
|---|---|
| `port/system/port.h` | the options, the phases of a picture, the settings, and functions used everywhere |
| `port/display/widescreen.h` | the size of the picture and the factors for 16:9; included before every source file |

Changes in the game's files are marked by names that begin with `port_`, `PORT_` or `O_`. In a folder of the game a line like this brings our code in:

    #include "port/world/fog_pass.h"

## 7. Dynamic detail and other decisions for each picture

The chip reports when it begins and ends its work. From these times `port/system/frame.c` decides two things:

- **Coarser shading**, only with DETAIL set to DYNAMIC. There are three steps. At 60 pictures a second it goes one step up when pictures come late and the chip needed more than about 16 ms, and down again when there is room. [Details](world-drawing.md#2-detail-settings-shading-in-2x2-blocks)
- **Savings that cost processor time.** Some changes move work from the chip to the processor. They are used only while the chip is short of time (`O_tight_from`). They do not change the picture, so they may come and go at any time. [Details](world-drawing.md#options)

Without memory for the chip's reports, `O_gpu_timing` turns itself off.

## 8. The two builds

| | Player build | Test build |
|---|---|---|
| Made with | `./build.sh default.xbe` | `TEST=1 ./build.sh default.xbe` |
| `PORT_PLAYER` | defined | not defined |
| Debug link, benchmark, 1080 lines | no | yes |
| Options | fixed, apart from the settings | can be changed while the game runs |

Code that only tests need is inside `#ifndef PORT_PLAYER`. A few test options are still compiled into the player build, but nothing there can switch them on. More: [Testing](testing.md).
