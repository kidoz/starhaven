---
title: Build and test StarHaven
summary: Compile the engine, run its tests, check an installation and preview the documentation.
doc_type: how-to
status: verified
last_updated: 2026-12-30
source_files:
  - meson.build
  - tests/meson.build
  - justfile
  - tools/build_inventory.py
  - tools/smoke.py
  - tools/campaign.cpp
  - tools/render_check.py
---
# Build and test StarHaven

Run the commands below from the repository root. Building and running the
automated suite requires no game files.

## Prepare a compiler and dependencies

Install a C++20 compiler, [Meson](https://mesonbuild.com/) and
[Ninja](https://ninja-build.org/). Use a developer shell where the compiler
is on your path. On Windows this can be the Visual Studio developer prompt.

Meson looks for SDL3 and zlib and can build them from the pinned sources in
`subprojects/`. The project also uses Catch2 v3 and minimp3. Allow network
access for the first configuration when the required packages are absent.
On Linux, installing SDL3 development files through your package manager
avoids having to set up SDL's own build dependencies.

## Build for play

```sh
meson setup buildRelease --buildtype=release
meson compile -C buildRelease
meson test -C buildRelease --print-errorlogs
```

Run `./buildRelease/starhaven` or `buildRelease\starhaven.exe` and follow
[Play StarHaven](play.md). To rebuild after an edit, repeat the compile
and test commands. Use `meson setup --reconfigure buildRelease` to refresh
an existing configuration.

If you use [just](https://just.systems/), `just release` also writes
`buildRelease/dependency-inventory.json`. To produce the same file after a
manual build, run `python3 tools/build_inventory.py buildRelease`. It includes
tool versions, dependencies reported by Meson and the pinned archive hashes
for the subprojects used in this build.

## Work on the engine

Use a separate debug directory for development.

```sh
meson setup buildDir
meson compile -C buildDir
meson test -C buildDir --print-errorlogs
```

For a focused run, append the test name, for example
`meson test -C buildDir game_session`. The [engine overview](../explanation/architecture.md)
maps the code to its tests. The optional `just check` command runs formatting
checks, clang-tidy, the automated suite and the documentation checks.
It requires clang-format, clang-tidy and uv.

## Check a local installation

Point the tools at your own installation. On PowerShell use
`$env:STARHAVEN_GAME_DIR = 'C:\Games\MM6'` to set the environment variable.

```sh
export STARHAVEN_GAME_DIR="/path/to/MM6"
./buildDir/data_info --smoke
just smoke --no-music
```

The first command after setup loads the maps and reports failures and
placeholder rows separately. The second drives startup, party creation,
movement, directory input, a combat turn, saving and reloading in a temporary profile. It skips
opening movies. Add `--smoke-event N` to check a particular starting-map
event. An event that opens a building also exercises the establishment screen.

## Check campaign progress

Run `just campaign` for the main quest or `just campaign --side` to include
two optional hand-ins and all fifteen obelisks. Use `just campaign --opening`
to exercise movement, combat and recovery through the first council award.
The longer `--walk` diagnostic can stop at an unfinished route. See
[what each run verifies](../explanation/campaign-completion.md#extended-and-walking-checks).

## Inspect maps and rendering

With the same environment variable set, use the following tools to narrow
down a compatibility issue.

| Command | Result |
| --- | --- |
| `./buildDir/starhaven --maps` | List maps by name and file. |
| `./buildDir/odm_info OutE3.Odm` | Inspect an outdoor map. |
| `./buildDir/blv_info D01.Blv` | Inspect an indoor map. |
| `./buildDir/evt_info OutE3 3` | Inspect the steps in one map event. |
| `./buildDir/starhaven OutE3.Odm --no-music --screenshot frame.ppm` | Save a single frame locally. |
| `./buildRelease/starhaven CD1.Blv --no-music --bench 120` | Measure 120 frames with optimizations enabled. |

The launcher accepts `--pos X,Y,Z` and `--look YAW,PITCH` for repeatable
camera placement. The vertical axis is Y and angles are in degrees. See
[renderer performance](../rendering/performance.md) for measurement context.

## Check graphics

Set `STARHAVEN_GAME_DIR` to your own installation. The following commands
build the release executable and run the checks with dummy SDL drivers.

```sh
just graphics
just graphics --record /tmp/starhaven-baseline.json
just graphics --compare /tmp/starhaven-baseline.json
```

The check captures each scene twice, including indoor and outdoor views,
day and night, a riverbank, a close tree, shops, spell selection and
equipment. It checks repeatability, daylight, landscape detail behind the
tree, the castle background, the creation mask, the camp landscape and
the equipped portrait. It also compares mouse navigation at different
window scales for the pack, spellbook, title load screen, pause menu and
display settings. In a disposable profile it saves a party, cancels an
overwrite and compares the two load routes. It checks map zoom, the
compass frame masks and all three Wizard Eye marker types on both maps.
Temporary screenshots are deleted. The optional JSON contains pixel
hashes, the frame count and stage timings. Keep the baseline local and
compare with the same game data and build environment.

The default benchmark uses 120 frames on each of four maps. Comparison
fails if any image changes or if a map's median or 95th percentile frame
time increases by more than 25%. Set `--max-regression` to change the
percentage. Use `--frames 0` on both runs for image checks alone.
Inspect deliberate visual changes before recording a new baseline.

To reproduce a mouse route locally, repeat `--click X,Y` with `--screenshot`.
Coordinates refer to the 640 × 480 game image, starting at its top left.
Each click runs on a separate frame. This example opens the first party
member's pack from the character sheet at 3× scale.

```sh
./buildRelease/starhaven OutE3.Odm --no-music --no-movies --scale 3 --sheet 1 \
  --click 336,61 --screenshot /tmp/starhaven-pack.ppm
```

Capture the first playable frame through the title and party screens with
the installed resources.

```sh
./buildRelease/starhaven --title --no-music --no-movies --click 540,30 \
  --click 540,450 --screenshot /tmp/starhaven-new.ppm
```

## Preview the documentation

Use [uv](https://docs.astral.sh/uv/) with Python 3.14 and the locked
dependencies. Run `just docs-check` to validate metadata and build the site
in `site/`. To preview it locally, run the following commands.

```sh
uv sync --locked
uv run --locked mkdocs serve
```

Follow the [documentation standard](../contributing/documentation-standard.md)
when adding a public page.
