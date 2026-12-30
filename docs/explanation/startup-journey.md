---
title: "Startup journey compatibility contract"
summary: "Evidence boundaries and reproducible traces for launch, opening media, title choices, party creation, loading, and entry into New Sorpigal."
doc_type: explanation
status: partial
last_updated: 2026-12-31
source_files:
  - src/game/startup_flow.cpp
  - src/game/new_game.cpp
  - tests/test_new_game.cpp
  - src/game/startup_media.cpp
  - src/game/startup_media_player.cpp
  - src/application/input_router.cpp
  - src/presentation/menus.cpp
  - src/core/platform/game_install.cpp
  - src/application/game_loop.cpp
  - src/game/game_session.cpp
  - src/game/save_repository.cpp
  - tests/test_startup_journey.cpp
  - tests/test_startup_flow.cpp
  - tests/test_startup_media.cpp
  - tests/test_game_install.cpp
tags:
  - mm6
  - startup
  - title-screen
  - new-game
  - compatibility
---
# Startup journey compatibility contract

This page freezes the evidence-backed journey from launching StarHaven to a
playable first visit to New Sorpigal. It deliberately separates MM6 behavior
from StarHaven implementation status. Claims about the original game are tagged
`observed`, `inferred`, or `unknown`; an unknown is not a compatibility
requirement.

No proprietary capture, decoded payload, executable byte sequence, or game file
is reproduced here. The artifact names and numeric state below are
non-expressive facts needed to reproduce the observations against a user's own
legal installation.

## Scope and evidence boundary

This contract covers:

- installation discovery before opening media;
- the opening video entries and their order;
- skip behavior and the four title choices;
- the New and Load input journeys;
- the first map, position, facing, and loading-screen boundary;
- completion of Credits and recovery from an invalid load.

It does not specify MM6 save-file compatibility, exact transition timing,
loading progress arithmetic, or startup behavior for other Might and Magic
versions.

The supporting references are the [VID container](../formats/vid.md),
[Smacker stream](../formats/smacker.md),
[interface panels](../formats/interface-panels.md), and
[party runtime record](../formats/party-record.md) pages.

## Opening media in MM6 1.2

On 2026-12-30, read-only inspection of the local `Anims2.vid` directory and
SMK2 headers yielded the following measurements. Each frame has a nominal
duration of 66.66 ms. The audio column counts nonzero track descriptors.

| Entry | Encoded size | Frames | Nominal seconds | Audio descriptors |
| --- | --- | ---: | ---: | ---: |
| `3dologo` | 640 × 480 | 81 | 5.399 | 1 |
| `jvc` | 640 × 480 | 90 | 5.999 | 1 |
| `MM6Intro` | 320 × 240 | 2,047 | 136.453 | 2 |
| `credits` | 640 × 480 | 1,875 | 124.988 | 1 |

The MM6 1.2 startup path can request all three opening entries in the
order above. It checks a shared flag after each of the first two requests
and can continue directly to the title. Credits has a separate call site.
The installed data and call order are **observed**. A Sikarugir Wine run of
the unmodified 1.2 build confirmed that reel order, full-canvas presentation
and Escape setting the direct-to-Title path from every opening reel. Bare-metal
Windows timings, exact non-Escape skip scope and audible audio tracks remain
**unknown** pending a Windows audio/runtime trace.

## MM6 compatibility observations

| Journey fact | Evidence status | Compatibility statement |
| --- | --- | --- |
| Opening order | observed | The full executable path requests `3dologo`, `jvc`, then `MM6Intro` before title setup. The visible sequence may depend on settings and input. |
| Skip | observed (Sikarugir Wine run of 1.2, three fresh instances) | Escape during any of `3dologo`, `jvc` or `MM6Intro` skips all remaining opening reels straight to Title. Holding Escape across into Title does not activate a menu item. Mouse click and another key (`A`) did not reach Title quickly, so they do not skip all reels; whether each advances one reel or is ignored remains `unknown`. A bare-metal Windows check is still open. |
| Title choices | observed | The title art presents New, Load, Credits, and Exit. |
| Title plate geometry | observed | The menu's four stone plates stack on the sky at the painting's right edge: the install's `Title.pcx` (640x480) bakes them in, and the separate `MMNEW1`/`MMLOA1`/`MMCRE1`/`MMESC1` bitmaps match one plate each at 135x45. Aligning the four `Start00a` through `Start00d` images with the painting places their upper left corners at x 482, y 9 with a 62-pixel pitch. `MM6TITLE.PCX` is the same painting without any plates; the original's keyboard-focus look is `unknown`. |
| New destination | observed | New creates the party for `oute3.odm`, New Sorpigal. |
| New position and time | observed | MM6 initializes the party at 09:00 at x = -9728, y = -11319, z = 160, facing 512 of 2048 (north), with level pitch. See the [party runtime record](../formats/party-record.md#where-a-new-game-begins). |
| Loading pictures | observed | The loading-screen object names `loading.pcx`, four travel/game-over variants, a `fireball` sprite, and `bardata`; it has two modes and a progress rectangle. |
| Loading mode selection | unknown | The evidence does not yet tie each New, Load, or map-transition path to one of the two modes, nor establish exact progress updates. |
| Load selection | unknown | The original game's slot-list layout, default slot, corrupt-slot response, and cancel path are not established by this trace. |
| Credits completion | unknown | Returning to Title after the credits reel is StarHaven's explicit recovery rule; this note does not claim the original return target has been independently observed. |

## Reproducible input traces

Build once, then point the commands at a legal installation. Archive inspection
is read-only, and no extracted output is needed:

```bash
meson setup buildDir
meson compile -C buildDir
STARHAVEN_GAME_DIR=/path/to/mm6 ./buildDir/play_smk --list
./buildDir/starhaven --game-dir /path/to/mm6
```

Check for `3dologo`, `jvc`, `MM6Intro`, and `credits`. Record any missing
entries. Keep the listing and captured frames out of the repository.

The following traces describe StarHaven. The 1.2 New dispatcher
separates the editable party and preset paths. The original handler
references `Segue_bg.pcx`, `Seg_scrl.pcx`, `quick.fnt`, `intro.str` and
the two button images. The 512 × 900 panorama and embedded NUL-separated
story paragraphs are read from the installation. Scroll speed, highlight
style and navigation shortcuts are engine choices.

### New path

| Step | Input | Expected observation |
| --- | --- | --- |
| 1 | Launch without a map or debug option. | The 3DO logo is active. The world does not accept movement. |
| 2 | Press Escape during `3dologo`. | Opening sequence skips to Title (`observed` under Sikarugir Wine). Non-Escape skip scope is still `unknown`. |
| 3 | Press Escape during `jvc` or `MM6Intro`. | Opening sequence skips to Title. |
| 4 | Choose New with the pointer or N. | The story scrolls. Escape returns to Title. |
| 5 | Press C or click Create Party. | The editor starts with 50 points and the observed base stats/skills. In the Wine native run, Escape from the editor returned to **Title**; StarHaven's editor Escape/Back currently returns to Story via `creation_return_`, which is an open discrepancy pending a native button-vs-Escape trace. |
| 6 | Spend all points and choose both electives per seat, then confirm. | Loading prepares the edited party. |
| 7 | Repeat through step 4 and choose Quick Start with Q or a click. | The [preset party](../formats/party-record.md#where-a-new-game-begins) goes through the same loading boundary. |
| 8 | Check the clock and compass before moving on each route. | The party enters `OutE3.Odm` at 09:00 facing north toward the gate. |

Repeat steps 1–3 without pressing a key to check decoder completion.
The media log includes the outcome, frame count and elapsed time. The
intro uses nearest-neighbor scaling to fill the logical 640 × 480 display.
StarHaven decodes audio track zero. Verify track selection and actual
scaling separately on a native reference system.

### Load path

Prepare a valid StarHaven slot by reaching the world and pressing F5, then
restart:

| Step | Input | Expected StarHaven observation |
| --- | --- | --- |
| 1 | Launch and finish or skip each opening reel. | Title appears. |
| 2 | Press `L`, or click Load. | Seven rows are visible at once. Across the nine slots, each row shows the saved map and day or the reason a slot cannot load. |
| 3 | Select a valid slot and confirm. | Loading prepares the map, party, position and world memory before movement becomes active. |
| 4 | Repeat with an empty or corrupt slot. | Selection stays available. Choose another slot or press Escape to return to Title. |

The slot layout and recovery choices describe StarHaven. Their correspondence
to the original game remains unverified.

## StarHaven behavior and remaining gaps

| Area | StarHaven behavior | Compatibility consequence |
| --- | --- | --- |
| Resource discovery | `--game-dir`, a persisted per-user setting, then `STARHAVEN_GAME_DIR` are validated without writing to the install. A 640x480 recovery window can select another folder. | Player-facing boot recovery is implemented; opening videos remain optional later in the flow. |
| Opening and title | `StartupFlow` owns both logos, intro, title, story, credits, and skip transitions. `StartupMediaController` owns one decoder at a time and reports finished, skipped, unavailable, or failed reels. Escape during opening (`MediaEscapeSkipped`) goes directly to Title; non-Escape `MediaSkipped` advances one reel. `--no-movies` reaches Title without changing game state. | Opening playback completes before map construction; reel order, Escape skip scope and failure cleanup are testable without SDL or proprietary data. |
| New | Title New opens the story. Create Party and Quick Start share a loading path. | A failed load returns to the editor with the draft intact or to the story for a preset retry. |
| First view | `make_new_game_state` sets minute 540 and north (180° renderer yaw). The [adventure screen layout](../formats/interface-panels.md#adventure-screen-layout) uses the observed panel origins. | The render check compares Title → New with a fixed 09:00 camera. Loading keeps the saved pose and time. |
| Load | Title Load opens the seven visible rows of the nine-slot selector and validates each slot. | An invalid slot leaves the selector usable. |
| Loading | Loading prepares the map memories, world and party before play begins. | A failed destination leaves the active world intact. |
| Credits | The `credits` reel returns to Title on finish, skip, unavailable media, or Back. | This is a deliberate recoverable engine rule while the original return behavior remains unknown. |

## Testable requirements

The current StarHaven regression checks cover these behaviors:

1. Preserve `3dologo` → `jvc` → `MM6Intro` → Title order. Bypass missing entries.
2. Send Escape during opening directly to Title without activating a title
   choice from a held key. Non-Escape skip advances one reel in StarHaven's
   current policy.
3. Expose New, Load, Credits, and Exit at Title.
4. Put a new party in `OutE3.Odm` at 09:00 at the observed coordinates, facing north. Preserve saved time and orientation on Load.
5. Treat missing media and invalid saves as recoverable startup results.

Verifying the complete MM6 opening also requires a run with `jvc` present.
Record the loading mode, slot behavior, skip scope and Credits return
destination separately.

The SDL-free transition contract is covered by `tests/test_startup_flow.cpp`;
media lifecycle behavior by `tests/test_startup_media.cpp`; and installation
precedence and failure diagnostics by `tests/test_game_install.cpp`. All three
suites use synthetic state, media structures, and filesystem fixtures only.
