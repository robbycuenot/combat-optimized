# Memory, disk and sound

The original Xbox has 64 MB of memory, shared by the processor, the graphics chip, the sound chip and the system. The original game uses nearly all of it. Higher resolutions need larger picture buffers, so memory had to be found elsewhere, without changing how the game behaves.

"KB" and "MB" are 1024-based. "Measured on the console" means on one development console; "offline" means on a PC, with the real game data or a frozen moment of the game. Level names such as b30 are the names of the map files.

Paths beginning with `port/` are our own code, in `src/port/` of this repository. Paths beginning with `source/` are the decompiled game with our changes, see [Our code and the game's](architecture.md#6-how-our-code-is-included). Options are explained in [options.md](options.md). Some options only act before a level loads or before the game starts.

## Where the memory goes

| Block | Size | Notes |
|---|---|---|
| Game state | 3,348 KB at 0x80061000 | everything a checkpoint saves; address and layout as in the original |
| Level block | 22 MB at 0x803A6000 | tags (all data of the level), and at its end one level section, the part the player is in |
| Texture cache | 22 MB in the original | smaller here at high resolutions, see below |
| Sound cache | 4 MB | as in the original (2.5 MB at 1080 lines) |
| Picture buffers | depends on the resolution | two or three pictures and one depth buffer |

The state and the level block must lie at these addresses, because the map files and saved games contain addresses. They are therefore taken first, before Direct3D starts (`port_fixed_memory` in `source/cache/physical_memory_map.c`). When they were taken later, with 1920x1080 buffers, something small was in their way in about half of all starts.

## Making the level smaller

### Model corners (`O_slim_corners`, default 2)

- **Original:** every corner of a model takes 32 bytes. Eight of them hold two directions that only the programs for reflecting glass and water read.
- **Now:** when a level has loaded, all other corners are packed to 24 bytes. Parts that are the same twice are kept once. With value 2, models that nothing in the level can create are left out, and the index lists move up behind the corners. The freed memory is one piece.
- **Same result because:** the remaining 24 bytes are copied unchanged. Offline, every corner of the frozen battle was fetched as the chip would fetch it, and all bytes the chip's programs read were the same. The packing was compared for all ten campaign levels.
- **Gain:** 828 to 2,024 KB per level, from the real code on the real levels, offline. For b30 the console confirmed the calculated sum of this and the next item (see the texture cache below).
- **Limits:** the list of unused models belongs to exact versions of the campaign maps (checksum and size). Other maps keep all models. If a `cheats.txt` is on the disc, which can create anything, nothing is left out. If the data is not in the expected order, it stays as it is.
- **Files:** `port/models/slim_corners.h`, `port/models/slim_corners_pack.h`, `port/models/unused_models.h`; drawing in `port/chip/corner_places.h` and `port/chip/d3d_fast.c`.

### Collision data (`O_packed_bsp`, default 1)

- **Original:** the shape that shots, characters and vehicles collide with is stored with 32-bit numbers, although the numbers in the levels are small.
- **Now:** it is packed at load into 16-bit numbers (24 bits for one kind). The section is read from the disk in two parts and pushed to the end of the level block. The room this leaves stays in the same place when the section changes.
- **Same result because:** all index values survive the packing. Offline, 9.4 million elements from 67 sections and 2,675 models were equal after unpacking, and frozen game steps gave the same state.
- **Gain:** 743 to 1,176 KB per level. The processor time was only estimated with a model of its cache: about the same or slightly less. Not measured on the console separately.
- **Limits:** `packed_bsp_fits` checks the counts first; a level that does not fit keeps the original form. Of the multiplayer maps only Blood Gulch was tried. An edge without a second surface is stored as 65535, and the code that reads edges turns that back into "none". No campaign level has such an edge.
- **Files:** `port/collision/packed_bsp_nodes.h`, `port/collision/packed_bsp_surfaces.h`, `port/collision/packed_bsp_load.h`; `source/cache/cache_files.c`. All code that reads collision data uses the `COL_...` macros.

### Memory that is idle most of the time (`O_idle_memory`, default 3)

| Bit | What | Gain | Default |
|---|---|---|---|
| 1 | Index lists (192 KB) and a pool of matrices (96 KB) for one picture lie in the bottom of the main thread's 512 KB stack | 284 KB | on |
| 2 | The buffer for a developer's statistic is only taken when something is counted | 140 KB | on |
| 4 | The code of the film player is unloaded and read again for each film | 96 KB | **off**: loading it again is not proven to work |

The gains are counted from whole memory pages, offline.

Bit 1 works because only the game step uses the stack that deeply, and drawing starts with empty lists every time. The risk: drawing must stay within the other 224 KB. The deepest path found by reading the compiled code needs about 175 KB; calls through pointers could not be followed. A test build measures it: write 1 to `port_stack_watch`, and the log names each new most. Do not measure speed meanwhile. Files: `port/memory/idle_memory.h`, `port/memory/idle_memory_code.h`.

### Tables that give their pages back (`O_idle_pages`, default 3)

| Bit | What | Gain | Default |
|---|---|---|---|
| 1 | The tables of our own menus are only in memory while the main menu or a pause menu is there | 88 KB | on |
| 2 | The list of what a falling body can touch lies on the stack; it is emptied before every use anyway | 44 KB | on |
| 4 | The texture cache gets what 1 and 2 save, from the next start on | – | **off** |

The kernel gives whole pages back and takes them again, as it does for unloaded parts of a program. Together they give 124 KB net. If there is no memory when a menu opens, the pause menu is the game's own, without DISPLAY SETTINGS. Files: `port/memory/idle_pages.h`, `port/memory/idle_pages_code.h`.

## Textures

The game keeps textures in a cache and reads missing ones from the disk.

### Smaller pages

The original hands out 16 KB at a time and wastes the end of the last page. With 4 KB pages the same textures need about 12% less (offline). File: `source/cache/xbox_texture_cache.c`.

### A cache made of several pieces (`O_texture_pieces`, default 3)

- **Original:** the cache is one block of memory.
- **Now:** it can take in further pieces: the room freed by the model corners (bit 2) and the room between the tags and the current section (bit 1). All pages are numbered one after the other. A page that is always "in use" stands between two pieces, so no texture can cross a border.
- **Gain:** on b30, 935 more pages of 4 KB (3,740 KB), read on the console. That is the calculated 2,024 KB from the model corners plus 1,716 KB from the room behind the tags. In the 720-line mode the cache's own memory there was 677 pages of 16 KB.
- **Limits:** the pieces must be given back before a new level loads or the section changes. The game then waits until the chip is idle and reads those textures again. Films and the copying of maps take the pieces out for that time.
- **Files:** `port/memory/texture_pieces.h`, `port/memory/texture_pieces_code.h`. `port/test/texture_pieces_test.h` is for offline tests only.

### When the cache is full (`O_softer_textures`, default 3)

- **Original:** a texture without room is drawn as a striped stand-in.
- **Now:** it is loaded without its finest level, or without two, which takes a quarter or a sixteenth of the room. As soon as there is room, the whole texture is read in the background and takes over.
- **What differs:** a texture may look soft for a moment. This is an agreed difference. Textures under 64 dots stay as in the original.
- **What has no smaller level** (bit 2), such as the pieces of the HUD and of the menus: they are drawn last, when every texture is in use, and were missing as long as the view stayed. Now each picture notes what was missing. Before the next one, one large texture is loaded again without its finest level and the missing piece gets the place. Seen in the escape pod at the start of the level "Halo" at 1080 lines when the cutscene is skipped at once: ammunition, shield bar and the pause menu's box were gone before, all are there now.
- **File:** `port/memory/softer_textures.h`.

### More room at 1080 lines (`O_texture_room`, default 1)

The picture stays the same. Bit 2 is off.

- **The section's room (bit 1):** the pieces above use the room in front of the level's largest section only. A smaller section leaves more, up to 6 MB in the space film of the first level. With this bit the last piece grows and shrinks with the section. Before a change the game waits until the chip is idle; textures in the part that is given back are read again.
- **The ends of the rows (bit 2, only at the start):** the chip stores a row of the picture as 8192 bytes, but 1920 dots need 7680. The pages at the end of each row are never drawn: 544 KB, or 272 KB in 4:3. They go back to the kernel, and the textures get one piece of the same size. Which pages these are is looked up at the start with marks. If the layout is not as expected, nothing changes.
- **Files:** `port/memory/texture_pieces_code.h`, `port/display/row_ends.h`.

### No texture in use is pushed out (`O_calm_textures`, default 0)

Only at 1080 lines, not tried on the console yet. **The picture differs** where a view needs more textures than there is room for.

- **Before:** a new texture pushes out one that the same picture still needs. That one is read again and pushes out the next.
- **Now:** a new texture without a free place is loaded without its finest levels. Between two pictures large textures in use give up their finest level until the given number of KB is free. This needs no disk.
- **What differs:** those textures have half as many dots each way, or fewer, and look softer close by.
- **File:** `port/memory/calm_textures.h`.

### A third picture buffer (`O_third_buffer`, default 225; `O_two_corner_buffers`, default 1)

With two buffers the chip must wait for the screen. At 720 lines a third one is taken if the texture cache then has to give up at most 225 pages of 16 KB. Otherwise the game goes on with two. The two sets of changing corners save another 192 KB there, see [A third picture buffer at 720 lines](world-drawing.md#8-a-third-picture-buffer-at-720-lines). Files: `port/display/third_buffer.h`, `source/rasterizer/xbox/rasterizer_xbox_draw_primitives.c`.

## Checkpoints and saved games

### Compatibility

The saved state has the original's address, size, build number and layout checksum. Nothing in it was moved or added. Function addresses in it are renewed after each load, by the original too. By reading, saves should work in both directions between the original and this version; this was not tried on a console.

**Rule for changes:** never change a structure in the game state, and never keep a value outside the state without a check on `port_state_loaded`. That counter goes up whenever the state is replaced: new level, checkpoint, saved game.

### Writing a checkpoint without a stop (`O_background_checkpoint`, default 3)

- **Original:** the game stands still while 3.3 MB are written, about 120 ms.
- **Now:**
  1. All 837 pages of the state are made read-only.
  2. A thread writes them to the disk while the game goes on.
  3. When the game changes a page that is not written yet, the processor reports a fault, and a copy of the old page is put aside first.
- **Same result because:** the file holds the state of the one moment of the checkpoint. Tested offline with 300 saves under random writes, none wrong.
- **Memory for the copies:** four pieces of 288 KB, borrowed from textures not used for the longest time. About 240 pages change during a save.
- **Fallback:** without room for the copies, or when large pages cover the state, or when the processor does not enforce read-only pages for the kernel, the checkpoint is written the original way, with the stop.
- **If the disk fails:** the game learns of it later than in the original. A checkpoint whose writing failed does not count: going back to it starts the level again, as the original does without a checkpoint.
- **Files:** `port/disk/checkpoint.h`, `source/saved games/game_state.c`, `source/saved games/game_state_xbox.c`.

`port_stall_finish` waits for a save under way, for about 30 seconds at most. It must be called before the state is read back or cleared, before the borrowed memory is used otherwise, and before the page fault handler changes.

### Settings file

Display settings are in `E:\halo-display.cfg`, separate from saved games. They are taken over only if the file can be read, carries our mark and has the right number of values. Otherwise the first settings stay. Files of the redrawn logo and film are in `E:\combat-optimized`.

## Disk

Measured on the console: 4 to 64 KB from anywhere on the disk take 13 to 15 ms, 1 MB takes 33 to 39 ms. The way to the place costs most, so splitting reads or changing their order gained nothing in a simulation.

| What | Original | Now | Option |
|---|---|---|---|
| `stabbed.txt` | a debug file about the full texture cache, at most every 10 seconds. From a disc it can never be written; from a hard disk it was, and the game waited | not written | `O_quiet_disk` 1 |
| Log lines | – | a thread writes them; a line written directly costs 10 to 50 ms | `O_background_log` 1 |
| Failed requests | while a level was copied: tried again without end when the system had no memory, and the game stood still | tried again for about 10 seconds, then an error | none |
| A level copy that stopped before it began | "in progress" for ever | reported as failed | none |

The effect of leaving out `stabbed.txt` was not measured separately. At 1080 lines, pictures of 160 to 390 ms came every 10 seconds before.

`O_wait_log` keeps the last 256 waits over 5 ms in memory, for the test tools. File: `port/system/wait_log.h`.

### Copying a level to the cache (always on)

A level lies packed on the disc or in the game's folder. Before it can be played it is unpacked to a cache partition of the hard disk.

- **Original:** reading, unpacking and writing mostly waited for each other. Afterwards all of the 22 MB level block was cleared.
- **Now:**
  - The disk reads until the read buffers are full, then it writes. It does not change between the two places for every piece.
  - Unpacking goes on meanwhile, 32 KB at a time. Four write buffers of 1 MB take the place of one of 4 MB, so the memory is the same.
  - The unpacking code (zlib) was rewritten: it reads 4 bytes at a time, has smaller tables, and copies and sums with MMX. It needs about 40 % fewer instructions.
  - Only the part of the level block that is not read from the disk is cleared, while the disk works.
- **Same result because:** the unpacked file is the same to the byte.
- **Measured on the console:** level d40 (268 MB) takes 12.9 s, c10 (247 MB) 11.9 s. Before, c10 took about 20.4 s.
- **Errors:** a file that ends too early, or a request the disk refuses, is reported as an error. The game no longer waits for ever.
- **Which level makes room:** the cache holds a few levels. The original replaced the one that was copied first. Now it is the one that was not played for the longest time.
- **Files:** `source/cache/cache_files_decompress_windows.c`, `source/cache/cache_files.c`, `source/cache/cache_files_windows.c`, `source/memory/zlib/inffast.c`, `source/memory/zlib/infutil.c`, `source/memory/zlib/infblock.c`, `source/memory/zlib/inftrees.c`.

### Every campaign level stays unpacked (`O_level_cache`, default 1)

- **Original:** the cache partition (Z:) has six places, two of them large enough for a campaign level. The third level that is played pushes out the first, which has to be copied again the next time.
- **Now:** when the game runs from a folder of the hard disk, a campaign level that is not on Z: is unpacked to `cache` in the game's own folder and stays there. All ten together need about 2.3 GB. From a disc, or without the room, everything is as before.
- **Limits it keeps:** at least 2 GB stay free on the drive. File names come from a fixed list of the ten levels, so nothing outside `cache` is ever written or deleted. Changed maps with other names use Z: as before.
- **When a file counts:** only when its size and its whole header are those of the packed map. The header is written last, after everything else is on the disk. A copy that was interrupted is recognized and made again.
- **If something fails:** the same level is copied to Z: behind the same loading screen, and nothing more is written to the folder until the next start.
- **Gain:** a level that is stored begins to load after 0.4 to 0.5 s instead of after 7 to 13 s of copying (test build, one console).
- **Checked:** offline on a simulated disk, with write errors, a full disk and about 710 power cuts. On the console: all levels that did not fit on Z: stored, loaded again after a restart, a copy interrupted by a restart, and one stored level compared byte for byte with the packed map.
- **Memory:** about 8.5 KB.
- **You can delete the folder** at any time. The game makes it again.
- **Files:** `port/disk/level_cache.h`; `source/cache/cache_files_windows.c`.

## Sound

The sound cache is as large as in the original, and the same sounds are kept or dropped by the same rules. Only the work became less:

| What | Why it was slow | Now | Files |
|---|---|---|---|
| Direction filter (`O_kept_ear_filters`) | 19 values went to the sound chip over a slow bus for each voice and picture, mostly the same as before | sent only when they change | `port/sound/ear_filters.h` |
| Waiting for the chip | room was asked for before each word | asked for once | patched by `mkxbe.py` |
| Distance and echo settings | a cosine, a root and a power for the same inputs again | the last 16 answers are kept | `port/sound/ear_filters.h` |
| List of sounds | each sound's object is somewhere else in memory | fetched ahead | `source/sound/sound_manager.c` |
| Wall between ear and sound | tested in each picture | an answer is used in up to 3 pictures while the ear has moved less than 0.3 and the sound less than 0.2 of the game's units; the test itself is faster (`O_line_of_sight`) | `source/sound/game_sound.c`, `port/simulation/line_of_sight.h` |
| Wall between ear and a new sound (`O_new_sound_lines`) | the long test for each, also for sounds too far away to be heard | the faster test, and none for those far away | `source/sound/game_sound.c`, `source/sound/sound_manager.c` |

The kept answers can make a change of muffling come up to 2 pictures late. The game's rules do not use it. The others send the same values. Not measured separately.

## System layer

### Large pages (`O_large_pages`, default 1)

- **Original:** memory is described to the processor in pages of 4 KB. Its table of recent pages is small, so it often has to look up addresses.
- **Now:** a second page directory describes the 64 MB in pages of 4 MB where possible. A 4 MB block is used only if all its 1,024 pages are plain memory in the usual order. The kernel still changes only its own directory; a fault handler and a check in each picture copy such changes.
- **Same result because:** both directories lead to the same memory.
- **Limits:** without memory for the second directory the option turns itself off. It must be off before another program starts. `port_large_pause` turns it off until the next picture, `port_large_off` for good. Only the first 64 MB are covered.
- **Memory below 16 MB:** to make room there the kernel moves other pages away, and one of them can be the page table of the program itself. It corrects only its own directory, so ours would lead to the old place until the end of the picture. In 0.83.0 the answers for [lens flares](world-drawing.md#lens-flares) did not: with more than 768 flares they were written over that page table, and the console restarted.
- **The guard** (`port/system/large_pages_guard.h`): the program reaches the kernel's functions that move or free such a page, or change its kind, through five entries of its import table. These now lead to small functions of ours. They load the kernel's own directory before the call, whoever makes it. Ours comes back at the end of a picture, built anew.
- **Gain:** not measured separately. **Files:** `port/system/frame.c`, `port/system/large_pages_guard.h`.

### Clock of the graphics chip (`O_gpu_clock`, `O_fan_speed`)

The player can choose 266 MHz instead of 233 MHz; the first setting is 233. The fan goes to 75% first, and without the fan the clock stays. If the processor reaches 68 °C or the board 58 °C, or if the sensors do not answer three times in a row, the clock goes back to 233 MHz and the fan to 100%, until the game is started again. The chip itself has no sensor. Before the game restarts or leaves for another program, and after a crash, the clock is put back and the console gets its fan control back. At 233 MHz the players' build does not touch the fan.

The original speed is the default. The faster one is outside what the chip was sold for, and choosing it is the player's own risk.

Measured on the console in two frozen battle scenes at 480 lines: at 233 MHz a picture took 5.9% and 7.5% longer than at 266. File: `port/system/frame.c`.

### Library functions

- `port/system/fast_libc.c`: compare, sort, sine, cosine and others of the C library, compiled for speed. They give the same answers. Sine and cosine remember 32 recent angles each and must only be called from the game's thread.
- `port/chip/d3d_fast.c`: replacements for 14 often used functions of Direct3D 8. They send the same commands, or leave out those that repeat what the chip already has. `mkxbe.py` puts a jump at the start of each old function.
- `port/chip/refused_commands.h`: when the chip refuses a command, the library stops the console. Here the refusal is noted and the game goes on.

### Log and crash report

The game keeps the logs of its last five starts and writes down crashes and freezes: see [log.md](log.md). It sends nothing by itself; SETTINGS, REPORT A PROBLEM does, see [reports.md](reports.md).

## In the source, but not in use

These are off in both builds. The test build can switch them on. Do not rely on them: most were only tried offline.

| Name | Idea |
|---|---|
| `O_cold_pages` | rarely used level data leaves memory and is read again when touched |
| `O_lent_sound_cache` | part of the sound cache lies in free level memory |
| `O_scattered_sound_cache`, `O_sound_cache_size` | sound cache in scattered pages, or smaller |
| `O_early_textures`, `O_checkpoint_room` | some textures are read before they are needed; more places for checkpoint copies |
| `O_early_level_copy` | copying the chosen level already begins behind the menu, while the difficulty is chosen (1) or the menu fades out (2) |
| `O_test_probe` | measures disk and data use (test build only) |
