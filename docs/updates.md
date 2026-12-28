# Updates in the game

SETTINGS, UPDATE looks for a new version on https://combat-optimized.cuenot.io, and installs it when the player presses A. Nothing happens without the player, and nothing is sent but the request for the file.

## What happens

1. The game fetches the first 640 bytes of `update.bin`: which version it is, and a signature.
2. If it is newer, and the player's original is there (`default-original.xbe`, or `default.xbe` when our program has another name), it asks.
3. It fetches the patch, makes the new program from the original in memory, and writes it as `NAME-update.xbe` beside the running `NAME.xbe`. No game data is downloaded.
4. It starts `NAME-update.xbe`. That keeps the old program as `NAME-previous.xbe` and puts itself in its place (`port_update_first`). A program cannot replace itself while it runs. The next start from `NAME.xbe` deletes `NAME-update.xbe`.

Every file is written under another name, read again and compared before it gets its real name.

## Safety

| Case | What happens |
|---|---|
| Update not signed with our key, or changed | refused before anything in it is used |
| Older or the same version | "You have the newest version" |
| Download damaged or cut off, wrong certificate, silent server | said, nothing is changed |
| Original missing or another version | said before the download |
| The result differs from what was signed | thrown away |

Two locks: HTTPS (the page's certificate must come from Let's Encrypt), and our own signature (RSA, 3072 bits, SHA-256) over the version and the digests of the original, the patch and the result. The dates of certificates are not checked, because a console whose clock ran out thinks it is 2000.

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
- The work borrows the memory the main menu leaves unused.
- The game's network library only speaks the encrypted protocol of system link. The updater sends and receives whole Ethernet frames through it, beside the game. It needs a router that gives out addresses (DHCP).

## Publishing an update

    python3 patcher/make_update.py make KEY.pem patcher/patch-data.js BUILD update.bin

`update.bin` goes to the release beside `patch-data.js`, and the page's workflow puts it on the page. The private key stays with the maintainer. Whoever has it can install programs on players' consoles; if it is lost, players need the patcher once more.
