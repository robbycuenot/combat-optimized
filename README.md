# combat-optimized

Halo: Combat Evolved for the original Xbox, recompiled and optimized: widescreen, higher resolutions and up to 60 frames per second, on the original console.

**Status: in preparation. Nothing is released yet.**

This is an unofficial project. It is not affiliated with or endorsed by Microsoft, Bungie or Halo Studios. It contains no game files: you need your own copy of the game.

## What it does

- 854x480, 960x540 and 1280x720, in 16:9 or 4:3
- 60 or 30 frames per second as the target, chosen in the game under Settings, Display Settings
- The game's logic still runs at its original 30 steps per second. Nothing about its rules, maps or balance is changed
- On the first start the console redraws the menu's logo from your own game files, sharp for your resolution
- If you want it, the console also remakes the intro film from your own copy: 16:9, 1280x720, at 30 or 60 frames per second. This takes about 3 or 9 minutes, once, and 70 or 135 MB. By our calculation 60 needs a hard disk that reads about 25 MB per second; we have not tried an original one
- Much of the drawing, animation, collision and memory code is rewritten to be faster

Measured on one console, in a heavy battle on The Silent Cartographer at 854x480 with full detail and the graphics chip at 266 MHz: about 56 frames per second on average. Calmer scenes hold 60.

## For players

A web page turns your own `default.xbe` into the optimized one, in your browser. Nothing is uploaded and nothing has to be installed. The page is in [`patcher/`](patcher/) and will be published with the first release.

You need an Xbox that runs unsigned software, with the game installed on its hard disk.

## Building from source

On Linux or WSL (Ubuntu 24.04 is what we use):

    sudo apt install git python3 make rsync patch clang lld llvm
    ./build.sh path/to/your/default.xbe

The script downloads the projects listed below at fixed versions, applies our changes and builds `work/out/combat-optimized.xbe`. No Xbox SDK is needed.

To make the data for the patcher page:

    python3 patcher/make_patch.py path/to/your/default.xbe work/out/combat-optimized.xbe VERSION patcher/patch-data.js

## What is in here

| Folder | Contents |
|---|---|
| `src/port` | our own code: display modes, timing, faster replacements, memory management, settings menu |
| `patches` | our changes to the decompiled game and to OpenCE's headers |
| `build` | build scripts, addresses of the library functions, the profile the compiler uses |
| `patcher` | the web page and the script that makes its data |
| `tools/film` | makes the table of motion for the intro film |

## Credits

This project stands on the work of others. See [CREDITS.md](CREDITS.md).

## License

[AGPL-3.0](LICENSE), like the decompilation it is based on. The license covers the code in this repository. It gives no rights to Halo itself, which belongs to Microsoft.
