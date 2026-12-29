# Documentation

## Where to start

**Players:** the [README](../README.md) is enough. [Display](display.md#1-settings) explains the settings, and [Known limits](overview.md#known-limits) says what does not work.

**Builders:** [Build and patcher](build-and-patcher.md), then [Testing](testing.md).

**Programmers:** in this order:

1. [Architecture](architecture.md): how the parts fit together
2. [Overview](overview.md): every change in one line
3. the page of the subject you want to work on
4. [CONTRIBUTING](../CONTRIBUTING.md) and [Testing](testing.md)

## All pages

| Page | What is in it |
|---|---|
| [architecture.md](architecture.md) | the parts of the program, one picture and one level load from start to end, memory, threads, how our code is included |
| [overview.md](overview.md) | all fixes and optimizations, agreed differences, known limits, what was tried and dropped |
| [display.md](display.md) | settings, video modes, widescreen, sharper HUD, loading screen, setup before the first menu, intro film |
| [world-drawing.md](world-drawing.md) | levels, models, lights, shadows, fog, smoke, commands to the graphics chip |
| [simulation-and-timing.md](simulation-and-timing.md) | 30 steps and 60 pictures, collision, characters, animation, what "the same game" means |
| [memory-and-disk.md](memory-and-disk.md) | where memory was found, textures, checkpoints, copying levels, sound, clock and fan |
| [updates.md](updates.md) | the updater in the game: what it does, its safety, how to publish an update |
| [log.md](log.md) | the log: its form, its events, freezes and crashes, reading addresses |
| [reports.md](reports.md) | SETTINGS, REPORT A PROBLEM: what is sent, and the form both sides keep to |
| [build-and-patcher.md](build-and-patcher.md) | building, merging with the player's file, the patch page, what must not be published |
| [options.md](options.md) | every option with its default and meaning |
| [testing.md](testing.md) | the test build, the debug link, the benchmark, checks |
| [layout.md](layout.md) | every file in one line |

## How to read these pages

- `port/...` is our own code, in `src/port/...` of this repository.
- `source/...` is the decompiled game. It is not in this repository. After a build it is in `work/halo/source/...`.
- `O_...` is an [option](options.md).
- **Step** is one of the 30 turns per second of the game's simulation. **Picture** is one image on the screen.
- **KB** and **MB** are based on 1024.
- **Lines** is the height of the picture: 480, 540 or 720.
- Levels are named after their map files. b30 is "The Silent Cartographer".
- **Player build** and **test build** are the two programs that can be made from this source, see [The two builds](architecture.md#8-the-two-builds).
- Measurements come from one console, many of them from earlier builds. "Not measured separately" means that no number for that change alone is known. "Offline" means on a PC, with real game data.
