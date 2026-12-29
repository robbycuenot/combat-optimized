# combat-optimized

Halo: Combat Evolved for the original Xbox, recompiled and optimized: widescreen, higher resolutions and up to 60 frames per second, on the original console.

**Status: test release [0.92.1](https://github.com/robbycuenot/combat-optimized/releases).** So far it has been tested on one console only. Not tried yet: an original hard disk, a console without Project Stellar, and a whole multiplayer match. Split screen was tried with one to four players on one map.

This is an unofficial project. It is not affiliated with or endorsed by Microsoft, Bungie or Halo Studios. It contains no game files: **you need your own copy of the game**.

## What you get

- **Widescreen and more dots:** 854x480, 960x540 or 1280x720, in 16:9 or 4:3, and 1920x1080 as an experiment. 854x480 and 960x540 need the display modes of Project Stellar; without them the game uses the nearest mode the console has.
- **Up to 60 frames per second.** The game itself still runs its original 30 steps per second. Its rules, maps and balance are unchanged.
- **Sharper displays:** HUD, letters, menu pictures and the menu's logo are redrawn on the console, from your own game files.
- **Checkpoints without a stop, and faster loading.** Levels are unpacked in about half the time, and each campaign level only once if the drive has room. The loading screen runs smoothly.
- **If you want it, an enhanced intro film**: sharp and at 60 frames per second, made on the console from your own copy.

[docs/overview.md](docs/overview.md) lists every change, what it gains and what it alters. It also has the [known limits](docs/overview.md#known-limits).

How fast is it? In one heavy battle on "The Silent Cartographer", at 854x480 with full detail, 0.84.0 reached 58.32 frames per second on average. That was measured on one console with the graphics chip at 266 MHz. At the chip's original speed, which is the default, it is somewhat slower: in two still scenes a picture took 5.9 and 7.5 % longer.

## What you need

- An original Xbox that runs unsigned software, with the game installed on its hard disk.
- Your own `default.xbe` from any North American printing of the game. The patcher tells you if yours is another one.
- For more than the original picture: a component (HD) cable, and 480p or 720p allowed in the dashboard.

It is made to work with an original 8 GB hard disk, at the chip's original speed and without Project Stellar. An original hard disk and a console without Project Stellar have not been tried yet.

### Supported version

Halo: Combat Evolved for Xbox, North America (title 4D530004), build 01.10.12.2276. All three printings of the disc work. Their programs differ only in signature, date and version number, their maps are the same, and the patched file is the same too.

| `default.xbe` | Size | SHA-256 |
|---|---|---|
| Before: 2001, first printing | 2,535,424 bytes | `ed3a8e962351ad6c4b3b620768fb6a0bda658963390252439ea036d5ede3a3ac` |
| Before: 2002 (Rev 1) | 2,535,424 bytes | `e0eca392e4aa0c174e60329a7a6799de6c1b18292cddb1905e46c20ca2fbfdde` |
| Before: 2003 (Rev 2) | 2,535,424 bytes | `4094e994243ddeae3f1b478bde6a7ee81498218ccd7c9d7bc2327db547d95aae` |
| After: 0.92.1 | 5,066,752 bytes | `dca2257bb4b48a995568ce71b4536d073a43d8112de4af3a264fd6fa750c6b8e` |

The page checks them by itself. To check a file in Windows PowerShell: `Get-FileHash default.xbe`. Versions before 0.87.0 only accept the one of 2003. Discs of other regions are refused for now. If yours is, please open an issue with its SHA-256 (never the file).

## Installing

A web page turns your `default.xbe` into the new one, in your browser. Your file is not uploaded. The page is [combat-optimized.cuenot.io](https://combat-optimized.cuenot.io), made from [`patcher/`](patcher/). Then:

1. In the game's folder on the Xbox, rename `default.xbe` to `default-original.xbe`.
2. Copy the new `default.xbe` into the same folder. The maps stay as they are.
3. Start the game. The first start asks for your resolutions and draws the logo, about a minute for each. For widescreen, go to SETTINGS, DISPLAY SETTINGS and set SHAPE to 16:9.

To go back, put the original file back.

### Updating

From 0.84.0 on, the game can do it: SETTINGS, UPDATE. It needs a network cable, a router that gives out addresses, and `default-original.xbe` in the game's folder. Every version from 0.84.0 on can be chosen there, and the one you had is kept beside the game as `default-previous.xbe`. Leave the console on until the game has started again. Older versions are updated as at first, with the web page. [docs/updates.md](docs/updates.md) explains how it works.

## Settings

In the main menu under SETTINGS, DISPLAY SETTINGS. In a level or a match, SETTINGS in the pause menu has them too, except the intro film.

**No picture after a change?** Hold BACK and press the right stick in for 5 seconds (up to 0.84.1: both sticks). All settings are reset and the game starts again in 480p 4:3, the picture of the original game. This works anywhere in the game, also when you cannot see anything.

**Recommended: 480P, 16:9, 60 FPS.** The first start is in 4:3, which every TV can show; set SHAPE to 16:9 for widescreen.

| Setting | Choices | At first | Notes |
|---|---|---|---|
| RESOLUTION | 720P, 540P, 480P | 480P | 480P runs fastest. 720P falls well below 60 in big fights |
| SHAPE | 16:9, 4:3 BARS, 4:3 DIRECT | 4:3 DIRECT | 4:3 runs faster. DIRECT is for Project Stellar |
| FRAME COUNTER | OFF, ON | OFF | |
| TARGET FRAME RATE | 30 FPS, 60 FPS | 60 FPS | |
| DETAIL | FULL, DYNAMIC, REDUCED | FULL | DYNAMIC is coarser for a moment when a picture would be late |
| SMOKE | FULL, LIGHT | FULL | |
| GRAPHICS CHIP | 233 MHZ, 266 MHZ | 233 MHZ | 233 is the original speed. The faster one makes the chip warmer and is your own risk |
| ENHANCED INTRO | OFF, ON | OFF | Making it takes about 10 minutes, once, and 180 MB |

[docs/display.md](docs/display.md) explains them in full.

## What it writes on the console

| File | What it is |
|---|---|
| `E:\halo-display.cfg` | your display settings |
| `E:\combat-optimized\` | the redrawn logo, and the enhanced intro film if you want it |
| `cache` in the game's folder | the campaign's levels, unpacked: up to about 2.3 GB, and only while 2 GB stay free. Not when the game runs from a disc |
| `default-previous.xbe` in the game's folder | the version you had before an update |
| `E:\halodbg.txt`, `halodbg-1.txt` to `-4.txt` | logs of the last five starts, with a report if the game froze or crashed. SETTINGS, REPORT A PROBLEM sends them |
| `E:\halo-reports.id` | a random number that keeps your reports together, made with the first one |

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
