# Contributing

## Three rules

1. **The same game.** The simulation keeps the original's rules, order of work and use of random numbers. Errors of the original stay in. A change to the simulation must give the same result as before it, bit for bit. How to check that is in [docs/testing.md](docs/testing.md); what to watch for is in [Rules for changes](docs/simulation-and-timing.md#rules-for-changes).
2. **The same picture**, apart from the [agreed differences](docs/overview.md#agreed-differences). A new difference has to be agreed on first and then added to that list.
3. **A way out for every shortage.** At 1280x720 only a few hundred KB are free. Every request for memory can fail, and the game must then go on the old way. The same holds for a full table, unusual data and a missing file.

It has to work on a console with the original hard disk, at the original clock and without Project Stellar.

## What must never be committed

- game files: `default.xbe`, maps, films, pictures or sounds taken from them
- a finished program, or a patch made from one
- files of Microsoft's SDK
- private data: network addresses, folders of your computer, names

`.gitignore` stops the usual ones, but look at what you commit.

## Changing our own code

It is in `src/port`, see [docs/layout.md](docs/layout.md). Build with `./build.sh path/to/default.xbe`, or with `TEST=1` in front for the [test build](docs/testing.md#the-test-build).

Most `.h` files there are not headers in the usual sense. Each is a part of one source file of the game and is included at one place in it. See [How our code is included](docs/architecture.md#6-how-our-code-is-included).

`.clang-format` has the form: tabs, one statement per line, 140 columns. The folders `chip`, `collision`, `effects`, `models`, `simulation` and `world` do not follow it yet; put them into it only in a commit that does nothing else.

Addresses, commands and registers get a name in `port/system/library.h`. A change of names, comments or form must give [the same program](docs/build-and-patcher.md#same-program).

## Changing the game's code

The decompiled game is not in this repository, only our changes to it, one patch for each folder below `source/`.

1. Run `./build.sh` once. The game with our changes is then in `work/halo`.
2. Work on a copy of that folder, because the next run of `build.sh` sets it back.
3. Make the patch of a folder again, here for `render`:

       git diff -U1 --full-index 5dad78f -- source/render > path/to/repository/patches/halo/render.patch

   `5dad78f` is the version of the decompilation that `build.sh` fetches.
4. Run `./build.sh` again and test what it makes, not your copy.

Keep changes to the game's files small. Put longer code into a file in `src/port` and include it.

## Names

- A file, option or function is named after what it does, never after a round of work, a person or a number.
- Files go into the folder of their subject.
- Everything of ours that the whole program can see begins with `port_`. Options begin with `O_`, options only for tests with `O_test_`.

## Options

A change that somebody may want to switch off gets an option:

1. Add the name at the **end** of `enum port_option` in `port/system/port.h`. The debug link uses the numbers.
2. Give it a default in `port/system/frame.c`. 0 means the old way.
3. Add it to [docs/options.md](docs/options.md) with its meaning, default and kind.

An option that is off by default because it did not help should be removed again, with a line in [Tried and dropped](docs/overview.md#tried-and-dropped).

## Comments

A file begins with three to eight lines that say:

- what it does;
- what the original did, and why that was slow or wrong;
- why the result is the same, or what differs;
- `Included by:` the source file it is a part of;
- `Option:` its option;
- `Needs:` what must be there or be called;
- `See:` the page in `docs/`.

In the code, explain why, not what. Give numbers only if they were measured, and say where.

## Before you hand it in

- Both builds, players' and test, finish without errors.
- The checks for your kind of change were run, see [What to run](docs/testing.md#what-to-run).
- The subject page, the line in [docs/overview.md](docs/overview.md) and [CHANGELOG.md](CHANGELOG.md) are up to date.
- You say what you did **not** test.

By contributing you agree that your work is under the [AGPL-3.0](LICENSE).
