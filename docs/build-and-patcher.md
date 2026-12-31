# Build and patcher

The finished program is a `default.xbe` made from two things: our compiled code, and the player's own copy of the game. The project never contains or hands out the player's part.

Three originals are supported, one for each North American printing of the disc. Their SHA-256 are in `build/retail.sha256`; the checksums before and after are in the [README](../README.md#supported-version) and in the notes of each release.

Paths beginning with `port/` are our own code, in `src/port/` of this repository. Paths beginning with `source/` are the decompiled game with our changes, see [Our code and the game's](architecture.md#6-how-our-code-is-included). Options are explained in [options.md](options.md).

## Building

On Linux or WSL with git, Python 3, make, rsync, patch, clang, lld and llvm (version 18 is used for releases):

    ./build.sh path/to/your/default.xbe

The result is `work/out/combat-optimized.xbe`.

| Setting | Effect |
|---|---|
| `WORK=folder` | where to work. On WSL a folder inside Linux is much faster |
| `TEST=1` | the test build, see below. Never publish it |
| `PORT_IP=a,b,c,d` | test build: address for the debug link |
| `HALO_GIT`, `OPENCE_GIT`, `NXDK_GIT` | other places to fetch the sources from |
| `NXDK` | a finished copy of nxdk. It is then not built here, and its library may contain paths of your computer |

### The steps

1. **`build.sh`** checks the player's file, and fetches three projects at fixed versions: the decompiled game, OpenCE (declarations of the Xbox system functions) and nxdk (C library). It applies our changes to the game, one file for each folder of its source in `patches/halo/`, and `patches/opence-xdk.patch`, and calls the next two scripts. The sources are reset each time, so it can be run again.
2. **`build.py`** compiles the game and `src/port` into `out/halo.exe`.
   - Three pieces of data (the sound effects program, the logo and the tone of the loading screen) are read from the player's file into `gen/`. They are not in the repository.
   - Functions of the original libraries are not compiled. Calls to them go to their addresses in the player's file, listed in `libsyms.json`.
   - `halo.profdata` tells the compiler which code is busy. Busy code is made fast, the rest small. This saved about 180 KB of memory.
   - To record a new profile, build the test build with counters: the same flags with `-DCOUNTING -fprofile-generate -mllvm -disable-vp=true`, and without `-fprofile-use` and `-SMALL`. Play the places that matter (the present profile: 17 fights of 10 levels, the same weight for each), read the counters over the debug link into a `.profraw` file, and turn that into `halo.profdata` with `llvm-profdata merge`. Keep `-SMALLSTEP`: functions that are compiled differently lose their counts.
   - Only code that runs more often than once per picture counts as hot. The compiler's own limit can fall just below that, and then nearly the whole picture is built into one function.
   - `-SMALLSTEP`: the folders of the game step are compiled for size. One step runs through about 400 KB of different code, far more than the processor's cache for code, so less code can mean less waiting. With the present profile the program gets 36 KB smaller (r84).
   - `-HOT=32 -BELOW=16`: only code that runs more than 32 times per picture is built into its callers without regard to size, and functions that run less often than 16 times are made small. The profile counts the game step four times over, so for its code the limits are 8 and 4: a step gains from calls that are built in, a picture from less code. The program is 110 KB smaller than with one limit of 4 for both, and by a model of the caches a step needs about .1 ms less and a picture about .2 ms (together with the new profile, not measured on a console).
   - A function whose branches change loses its counts, and the compiler guesses. The build names the busy ones: then it is time for a new profile.
   - The `.c` files of `src/port` are compiled apart from the game, without its link-time optimisation. The `.h` files are parts of the game's own source files.
   - The unpacking code (zlib) is compiled for speed, without the profile: no level was copied while the profile was recorded.
   - The old program is deleted before linking. If linking fails, the build stops with an error.
3. **`mkxbe.py`** merges both into an XBE.

### What `mkxbe.py` does

- It checks the digest of every section of the player's file.
- It empties the four places of the head where the printings differ: Microsoft's signature (256 bytes), and the date, the version and the alternate keys of the certificate (4, 4 and 256 bytes). Everything else in the three files is the same, code and data, and the maps and films on the discs too. So the finished program is the same whichever of them it is made from, and one patch serves all three. `make_patch.py` checks that nothing is taken from those places.
- It keeps the library sections (Direct3D, sound, network, Bink, Dolby) at their old addresses and drops the old game code. The new code begins at 0x3C0000 and has section names starting with `H`.
- It changes the start of the program so that it runs the new code, and adds four kernel functions to the import list.
- It changes the libraries in a few places:

| Place | Change |
|---|---|
| Direct3D and sound functions in the table `port_xdk_hooks` | a jump to our version |
| Direct3D's question where the chip is reading (4 places) | also understands our own command lists |
| A second start of the chip right after the first | removed |
| Sound filter | asks once for room instead of before each word |
| Network receive | test build only: calls the debug link |

Each place is checked for the expected bytes first. If one differs, the script stops.

- It adds the table for the intro film (`port/film/film_motion.tab`) as a section that is not loaded with the program.

The result is not signed. It runs only on consoles that accept unsigned programs.

### Players' build and test build

| | Players | Test (`TEST=1`) |
|---|---|---|
| Debug link over the network | no | yes |
| Test options changeable while running | no | yes |
| Benchmark player | no | yes |
| First settings | 480 lines, 16:9, original clock | 720 lines, faster clock |

The difference in the source is the symbol `PORT_PLAYER`.

### Same program

A change that is only about names, comments or the form of the code must give the same program. Build before and after it: the SHA-256 that `build.sh` prints must be the same, for both builds. If it is not, this shows where the two differ, first byte by byte, then for each function without the addresses in it:

    python3 tools/compare_programs.py OLD/out NEW/out

Two things that look harmless do change the program:

- **The name of a function or a global variable.** The linker orders things by it, and the profile knows functions by their names, so `build/halo.profdata` has to be renamed as well. Names of local variables, macros, options, types and fields are free.
- **The number of an option.** An unused one keeps its place.

## The patcher

`patcher/index.html` turns the player's `default.xbe` into the new one, in the browser. The file does not leave the computer.

| File | Purpose |
|---|---|
| `index.html`, `style.css` | the page |
| `page.js` | takes the file, shows what happens, loads the patch when it is needed |
| `404.html` | shown for a wrong address |
| `ring.js` | calculates the picture behind the page |
| `social.html`, `social.jpg` | the picture shown with links to the page, and the page it is a screenshot of (1200x630) |
| `favicon.svg` | the icon |
| `patch.js` | checks the file and applies the patch |
| `patch-data.js` | the patch; made for each release, not in the repository |
| `make_patch.py` | makes `patch-data.js` |
| `test.js` | tests |

### Making a release patch

    ./build.sh path/to/default.xbe
    python3 patcher/make_patch.py path/to/default.xbe work/out/combat-optimized.xbe VERSION patcher/patch-data.js
    node patcher/test.js patcher/patch-data.js path/to/default.xbe work/out/combat-optimized.xbe

Use only a players' build made by `build.sh` with its own nxdk. Search the XBE for your user name and home folder before publishing.

### Publishing it

`.github/workflows/page.yml` puts the page on https://combat-optimized.cuenot.io. It takes `patch-data.js` from the files of the newest GitHub release, test releases included. That of every release with an `update.bin` goes there too, as `patch-VERSION.js`, and `versions.js` lists them: the page starts with the newest, and older ones can be chosen. After a release, start the workflow by hand: `gh workflow run page.yml`. The two videos and their still pictures come from the release `clips`, which holds nothing else.

The page counts visits and finished patches (`count` in `page.js`), on the maintainer's own server. It uses no cookies and keeps nothing in the browser. Counted per day: the page or patched version, the site the visitor came from, country, region and city, browser, system and screen size. The network address is not stored; for two days a scrambled value made from it, the day and the browser keeps one visitor from being counted twice. Nothing about the chosen file is sent.

Releases are tagged `v0.83.0` for build r83, `v0.83.1` for its repair r83.1. From 0.84.0 on the build has the same number as the release (`version.h`). The tag must hold exactly the source the patch was built from.

### The format

A list of steps: "take these new bytes", then "copy so many bytes from that place in the original". It starts with `COP1`; numbers are in LEB128 (7 bits per byte). The whole is packed with gzip and written as base64 text into a JavaScript file, so the page also works when opened from a folder.

What the new file shares with the original is only referred to. Copies are at least 12 bytes long, so very short common pieces do appear as new bytes. In one earlier build (4,964,352 bytes) 4,070,542 bytes were new, and the patch file was 3.5 MB. Of the kept library sections, 134 bytes were in the patch: the changes in the table above.

### Safety

| Case | What happens |
|---|---|
| File over 64 MB, such as a disc image | refused before it is read |
| Not an XBE, empty, or cut short | refused, each with its own sentence |
| Another version, or changed before | refused, with the SHA-256 found |
| A printing that an older release does not know (before 0.87.0) | refused, and the newest release is named |
| Already the new version | the page says so |
| Damaged patch data | error, nothing is offered |
| Wrong result | thrown away; the result must match its SHA-256 |

The page's security policy (`default-src 'none'`) forbids it to contact any server; it only loads its own files. The browser must support `DecompressionStream` and `crypto.subtle`. Many browsers allow the latter only on `https` pages and local files.

To update, patch the **original** file again. A file made by an earlier release is refused as another version.

`test.js` covers the right file, an already patched file, one changed byte, a file that is not an XBE, damaged patch data and a wrong result.

## What must not be published

- `default.xbe`, map files, films, and any finished XBE
- the folders `retail`, `gen` and `out` in the work folder: they hold data from the player's file
- test builds, and patches made from them
- Microsoft SDK files

`.gitignore` covers XBE, map, EXE, ISO, BIN and object files, the standard work folder and `patch-data.js`. A work folder with another name inside the repository is **not** covered.

## Release notes

The text of each GitHub release is also shown on the page (`notes.js`) and prepared for the updater in the game (`notes.bin`, `notes2.bin`). `patcher/notes.py`
makes both when the page is published. GitHub turns the Markdown into HTML; the script takes only the words and a few kinds of
formatting from it (headings, lists, bold, code, links), so nothing in a release can put HTML into the page.
Everything from "Get it" on is left out too, since each release explains there how to install it.

All releases have the same form. Leave out the sections that would be empty, and keep `### Get it`: the page and the game stop there.

    One sentence that says it all.

    ### New
    - **What it is.** What it does for the player.
    ### Improved
    ### Fixed
    ### Good to know

    ### Get it
    ### Checksums

Write them so that they fit on a television at 640x480:

- no emojis: the game has no letters for them, and they are dropped
- tables at most 46 letters wide, counting the longest cell of each column and 2 letters between columns; two or three short columns
- the part before `### Get it` under about 1,900 letters

`python3 patcher/notes.py check NOTES.md` says what is wrong, so run it before publishing. The workflow warns about the same things.

From 0.90.1 on the game shows headings, bold and slanted words, lists, code, links (not to be opened) and tables, from `notes2.bin`. 0.90.0 shows
plain text, from `notes.bin`. In both, accents and special signs are written another way, and struck out words are removed. Check the scripts with
`python3 patcher/notes_test.py`. If this step fails, the page is still published, without notes.
After changing the text of a release, run the workflow "page" again.
