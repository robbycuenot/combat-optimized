# The log

The game writes what happens to `E:\halodbg.txt`. Each start begins a new file and keeps the four before it: `halodbg-1.txt` is the last one, `halodbg-4.txt` the oldest. So the log of a freeze is still there after the restart. A file grows to 240 KB at most; a crash or a freeze is written even when it is full.

SETTINGS, REPORT A PROBLEM sends these files, see [reports.md](reports.md).

## Form

Text, one event a line, so that it can be read without a tool and is still of use when the console was switched off in the middle of a line:

    #combat-optimized-log 1
    0.000 I session.start version=0.86.0 build=8600 kind=player clock="2026-12-28 19:36:02"
    0.261 I settings size=720p shape=16:9 fps_shown=0 fps_60=1 dynamic_detail=0 smoke=0 gpu_266=0 film=1 file=1
    58.102 I game.error level=2 msg="failed to open 'z:\\lastprof.txt'"

`seconds since the start, level, event, key=value ...`

- Levels: `D` detail, `I` information, `W` warning, `E` error, `F` the program ends here.
- An event is words of `a-z`, `0-9` and `_`, joined by dots.
- A value with spaces is in quotes, with `\"`, `\\` and `\n` inside. Only ASCII, 500 bytes a line at most.
- A name keeps its meaning. Readers pass over events and keys they do not know. Another form would be `#combat-optimized-log 2`.
- The clock is the console's own and often wrong. Never sort by it.

## Events worth knowing

| Event | Meaning |
|---|---|
| `session.start`, `session.end` | A missing end only says that the console was switched off, froze or crashed |
| `settings`, `system.processor`, `video` | What the player chose and what the console is |
| `memory` | Free memory at a place in the program |
| `level.change`, `.copied`, `.load`, `.loaded` | A change of level, step by step |
| `menu.screen` | The menu that opens |
| `pace` | Once a minute: pictures, how many took longer than 20, 40 and 100 ms, the longest, the game's step, free memory |
| `game.error` | What the game itself reports. Most are harmless and were there in the original: only levels 0 and 1 count as warnings |
| `freeze` | No new picture for 15 seconds. With `.thread`, `.stack`, `.chip`, `.chip_errors`, `.chip_target`, `.commands`: where the game's thread waits and what the graphics chip does. `freeze.over` follows when it went on |
| `crash` | With `.registers`, `.returns` and `.stack`. The game leaves after it |
| others with `msg="..."` | Words for people. `port_log("map copy: ...")` becomes the event `map_copy` |

## In the program

- `port_event('W', "game.error", text, "level=%d", n)` for values, `port_log("map copy: ...")` for words, `port_log("!map copy: ...")` for a warning (`port/system/log_and_crash.c`).
- The thread that writes checkpoints writes the lines too, so the game does not wait for the disk. Once a second it also looks whether the pictures go on (`port/system/freeze_report.h`). It only writes down what it finds. It never ends or restarts the game, because a slow disk can look like a freeze.
- Never log a player's name, a profile, a serial number or a network address. A crash report holds 192 bytes of the stack as they are.

## Reading addresses

    python tools/read_log.py halodbg.txt halo.map

`halo.map` is in `out/` of the build that wrote the log. Keep it for every version that is given to anyone.
