# StarHaven

StarHaven is a C++20 engine for **Might and Magic VI: The Mandate of Heaven**
on macOS, Linux, and Windows. It reads maps, artwork, sounds, and game rules
directly from your installation.

**You need your own legally obtained copy of the game.** This repository
contains no original game data. StarHaven does not bypass copy protection.
You can build the engine and run the tests without a game installation.

[Play StarHaven](docs/how-to/play.md) · [Build guide](docs/how-to/build.md) · [Documentation](docs/index.md)

## Quick start

Install a C++20 compiler, [Meson](https://mesonbuild.com/) and
[Ninja](https://ninja-build.org/). Run these commands from the repository root.

```sh
meson setup buildRelease --buildtype=release
meson compile -C buildRelease
./buildRelease/starhaven
```

On Windows, launch `buildRelease\starhaven.exe`. On first launch, select
the folder containing `MM6.exe` and `Data/`. StarHaven remembers the folder
and stores saves separately.

## What you can play

Explore outdoor areas and dungeons, switch between real-time and turn-based
combat, learn spells, hire companions, trade, travel and save your party.

All 55 playable maps load in the installation check. A fresh party can reach
the ending in the [main quest check](docs/explanation/campaign-completion.md#main-quest-check).
Run `just campaign --side` for additional quest and save checks. The
[walking check](docs/explanation/campaign-completion.md#extended-and-walking-checks)
covers the opening assignment. A full walking playthrough remains open.

[Follow the main quest](docs/how-to/main-quest.md) · [Known gaps](docs/open-questions.md)

## Contributing

Run `meson test -C buildRelease --print-errorlogs` to check your build.
The [engine overview](docs/explanation/architecture.md) explains where changes
belong. Use synthetic test fixtures and keep game files and extracted assets
out of contributions.

StarHaven is an independent compatibility project. It has no affiliation with
or endorsement from the rights holders of Might and Magic.
