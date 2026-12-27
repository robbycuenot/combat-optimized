# combat-optimized

Halo: Combat Evolved for the original Xbox, recompiled and optimized: widescreen, higher resolutions and up to 60 pictures a second, on the original console.

**Status: private and in preparation. Nothing has been released.** So far it has been tested on one console only.

This is an unofficial project. It is not affiliated with or endorsed by Microsoft, Bungie or Halo Studios. It contains no game files: **you need your own copy of the game**.

## What you get

- **Widescreen and more dots:** 854x480, 960x540 or 1280x720, in 16:9 or 4:3. 854x480 and 960x540 need the display modes of Project Stellar; without them the game uses the nearest mode the console has.
- **Up to 60 pictures a second.** The game itself still runs its original 30 steps a second. Its rules, maps and balance are unchanged.
- **Sharper displays:** HUD, letters, menu pictures and the menu's logo are redrawn on the console, from your own game files.
- **Checkpoints without a stop, and faster loading.** Levels are unpacked in about half the time, and each campaign level only once if the drive has room. The loading screen runs smoothly.
- **If you want it, a widescreen intro film**, made on the console from your own copy.

[docs/overview.md](docs/overview.md) lists every change, what it gains and what it alters. It also has the [known limits](docs/overview.md#known-limits).

How fast is it? In one heavy battle on "The Silent Cartographer", at 854x480 with full detail, an earlier build reached 56.4 pictures a second on average. That was measured on one console with the graphics chip at 266 MHz. At the chip's original speed, which is the default, it is somewhat slower: in two still scenes a picture took 5.9 and 7.5 % longer.

## What you need

- An original Xbox that runs unsigned software, with the game installed on its hard disk.
- Your own `default.xbe` of the one supported version. The patcher tells you if yours is another one.
- For more than the original picture: a component (HD) cable, and 480p or 720p allowed in the dashboard.

It is made to work with an original 8 GB hard disk, at the chip's original speed and without Project Stellar. An original hard disk and a console without Project Stellar have not been tried yet.

## Installing

A web page turns your `default.xbe` into the new one, in your browser. Nothing is uploaded. The page is in [`patcher/`](patcher/) and will be published with the first release. Then:

1. In the game's folder on the Xbox, rename `default.xbe` to `default-original.xbe`.
2. Copy the new `default.xbe` into the same folder. The maps stay as they are.
3. Start the game. The first start asks for your resolutions and draws the logo, about a minute for each.

To go back, put the original file back.

## Settings

In the main menu under SETTINGS, DISPLAY SETTINGS. In the campaign, SETTINGS in the pause menu has them too, except the intro film.

**No picture after a change?** Hold BACK and press both sticks in for 5 seconds. All settings are reset and the game starts again in 480p 4:3, the picture of the original game. This works anywhere in the game, also when you cannot see anything.

**Picture too narrow or too wide?** Some televisions show 480p and 540p in the wrong shape, because these are not usual television modes. Set the picture size of the television to "Stretch" (or "Full", "Wide") for 16:9 and 4:3 BARS. 720p does not have this problem.

**Recommended: 480P, 16:9, 60 FPS.** This is also what the game starts with.

| Setting | Choices | At first | Notes |
|---|---|---|---|
| RESOLUTION | 720P, 540P, 480P | 480P | 480P runs fastest. 720P falls well below 60 in big fights |
| SHAPE | 16:9, 4:3 BARS, 4:3 DIRECT | 16:9 | 4:3 runs faster. DIRECT is for Project Stellar |
| FRAME COUNTER | OFF, ON | OFF | |
| TARGET FRAME RATE | 30 FPS, 60 FPS | 60 FPS | |
| DETAIL | FULL, DYNAMIC, REDUCED | FULL | DYNAMIC is coarser for a moment when a picture would be late |
| SMOKE | FULL, LIGHT | FULL | |
| GRAPHICS CHIP | 233 MHZ, 266 MHZ | 233 MHZ | 233 is the original speed. The faster one makes the chip warmer and is your own risk |
| INTRO FILM | ORIGINAL, WIDE 30 FPS, WIDE 60 FPS | ORIGINAL | Making it takes about 3 or 9 minutes, once, and 70 or 135 MB |

[docs/display.md](docs/display.md) explains them in full.

## What it writes on the console

| File | What it is |
|---|---|
| `E:\halo-display.cfg` | your display settings |
| `E:\combat-optimized\` | the redrawn logo, and the widescreen film if you want it |
| `cache` in the game's folder | the campaign's levels, unpacked: up to about 2.3 GB, and only while 2 GB stay free. Not when the game runs from a disc |
| `E:\halodbg.txt` | a log of the last start, with a report if the game crashed |

You can delete all of them at any time; the game makes them again when it needs them. Saved games stay where they are and keep their form.

## Building from source

On Linux or WSL (Ubuntu 24.04 is what we use):

    sudo apt install git python3 make rsync patch clang lld llvm
    ./build.sh path/to/your/default.xbe

The script downloads the projects it builds on at fixed versions, applies our changes and makes `work/out/combat-optimized.xbe`. No Xbox SDK is needed. More in [docs/build-and-patcher.md](docs/build-and-patcher.md).

## Documentation

Start at [docs/index.md](docs/index.md). If you want to change something, read [CONTRIBUTING.md](CONTRIBUTING.md) first.

## Credits

- **[punpckhdq/halo](https://github.com/punpckhdq/halo)** and its contributors: the decompilation of the game that this project recompiles. Without it there would be nothing here.
- **[Grimdoomer](https://github.com/grimdoomer)**, for the [HD patch for Halo 2](https://github.com/grimdoomer/Halo-2-HD), which showed that high resolutions and a faster graphics chip are possible in a retail game on the original Xbox.

The other projects this one builds on are in [CREDITS.md](CREDITS.md).

## License

[AGPL-3.0](LICENSE), like the decompilation. It covers the code in this repository. It gives no rights to Halo itself, which belongs to Microsoft.
