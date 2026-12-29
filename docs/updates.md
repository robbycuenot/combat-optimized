# Updates in the game

SETTINGS, UPDATE looks for a new version on https://combat-optimized.cuenot.io, and installs it when the player presses A. The newest is chosen already; left and right choose another one, also an older one. Nothing happens without the player, and nothing is sent but the request for the file.

## What happens

1. The game fetches `versions.bin`: for each version 640 bytes that say what it is, with a signature. It lists the 16 newest, and asks. Meanwhile it fetches `notes2.bin`, the release notes, and shows those of the chosen version; up and down scroll them.
2. It looks for the player's original (`default-original.xbe`, or `default.xbe` when our program has another name).
3. It fetches `update-VERSION.bin`, which must begin with the same 640 bytes and holds the patch, makes the new program from the original in memory, and writes it as `NAME-update.xbe` beside the running `NAME.xbe`. No game data is downloaded.
4. It starts `NAME-update.xbe`. That keeps the old program as `NAME-previous.xbe` and puts itself in its place (`port_update_first`). A program cannot replace itself while it runs. The next start from `NAME.xbe` deletes `NAME-update.xbe`. If the player installs yet another version before that, it is `NAME-update2.xbe`.

Every file is written under another name, read again and compared before it gets its real name.

## Safety

| Case | What happens |
|---|---|
| Update not signed with our key, or changed | refused before anything in it is used |
| No newer version | "You have the newest version". An older one is installed only when the player chooses it |
| Download damaged or cut off, wrong certificate, silent server | said, nothing is changed |
| Original missing or another version | said before the download |
| Original of a printing the chosen version does not know (before 0.87.0) | said before the download, with the version to choose |
| The result differs from what was signed | thrown away |

Two locks: HTTPS (the page's certificate must come from Let's Encrypt), and our own signature (RSA, 3072 bits, SHA-256) over the version and the digests of the originals it can be made from, the patch and the result. The dates of certificates are not checked, because a console whose clock ran out thinks it is 2000.

## Release notes

`notes2.bin` is made from the GitHub releases when the page is published, see [build-and-patcher.md](build-and-patcher.md#release-notes); `patcher/notes.py` describes its form. For each version it has 4096 bytes: the build number, then the text in blocks (heading, paragraph, item, code, row of a table) with marks for bold, slanted, code and links. The Markdown has been read before the console sees it. The console only sets it in lines that fit, at every resolution and shape (`port_notes_set` in `settings_screens.h`), and shows any other byte as a space, so damaged notes do no harm. They are not signed: they are only words. If they are missing or do not arrive, the page works without them, and pressing A or B ends the wait.

## How it is built in

| Part | File |
|---|---|
| Always in memory: opening, closing, taking the old program's place | `port/update/update.c`, `files.h` |
| The work | `port/update/work.c` |
| Network | `port/update/network.c` with lwIP |
| Checking and making | `port/update/patch.c` with zlib |
| Secure connection | mbedTLS, set up in `port/update/tls_config.h` |
| The page | `port/menu/settings_screens.h`, made from the game's own screens |

- The code (about 390 KB) is in the sections `.upd*`, loaded only while the page is open. `build.py` puts the libraries there.
- The work borrows the memory the main menu leaves unused, for the network's buffers too: at 720 lines only about 420 KB of ordinary memory are free, and the page needs about 230 KB of them. When it opens, the background checkpoint gives back the 64 KB it keeps after the first one (`port_stall_give`), and the page's thread has its stack in the unused memory.
- The game's network library only speaks the encrypted protocol of system link. The updater sends and receives whole Ethernet frames through it, beside the game. It needs a router that gives out addresses (DHCP).

## Publishing an update

    op read "op://VAULT/ITEM/private key" | python3 patcher/make_update.py make - patcher/patch-data.js update.bin

On Windows the key can be kept in the key store of the user instead, where it cannot be taken out again: `make_update.py make windows:NAME ...`.

`update.bin` goes to the release beside `patch-data.js`. The page's workflow puts those of all releases on the page and makes the list; the web page offers the same versions. To withdraw a version, delete `update.bin` from its release and start the workflow. The list as a whole is not signed: whoever controls the page could leave versions out, but not add or change one. Versions before 0.84.0 cannot be offered, because they do not know how to take the old program's place. The private key stays with the maintainer. Whoever has it can install programs on players' consoles; if it is lost, players need the patcher once more.
