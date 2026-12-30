---
title: Engine architecture
summary: How StarHaven loads resources, advances a session, presents a frame and saves a campaign.
doc_type: explanation
status: verified
last_updated: 2026-12-30
source_files:
  - meson.build
  - src/application/game_loop.cpp
  - src/application/input_router.cpp
  - src/game/party_actions.cpp
  - tests/test_input_router.cpp
  - src/game/game_session.cpp
  - src/game/simulation.cpp
  - src/game/world_transition.cpp
  - src/game/save_repository.cpp
  - src/core/io/resource_limits.hpp
  - src/presentation/views.hpp
  - tests/test_game_session.cpp
  - tests/test_save_repository.cpp
---
# Engine architecture

The launcher, command-line tools and tests share the `starhaven_core` library.
This lets a test load a synthetic map, move a party or round-trip a save
without creating an SDL window.

## Where the code lives

| Path | Responsibility |
| --- | --- |
| `src/main.cpp` | Pass command-line arguments to the application. |
| `src/application/` | Resolve the installation, run startup, handle SDL input, coordinate gameplay and present frames. |
| `src/core/` | Read files, decode assets and tables, construct maps, handle collisions and rasterize geometry. |
| `src/game/` | Own campaign state, simulate movement and combat, run events and persist saves. |
| `src/presentation/` | Draw the world, service screens and interface. |
| `tools/` | Inspect formats, check installations and run developer workflows. |
| `tests/` | Exercise parsers and game rules with synthetic fixtures. |

The application loop still coordinates individual interactions, including
shop commands and script effects. Put reusable rules in the library so a
test can exercise them directly.

## From input to a frame

The [startup flow](startup-journey.md) controls when the world becomes
active. `InputRouter` owns title, menu and slot navigation. It consumes
repeated confirmation keys and blocks new actions while a submitted script
answer awaits dispatch. The loop performs the requested file or world change.

The application asks `FixedSteps` how much
simulation time has elapsed. `GameSession::advance` applies movement,
updates actors and combat, advances the clock and moves doors. In turn
mode a pending round advances the simulation once and walking pauses.
The application and campaign runner share strike selection, recovery,
chest traps, door commands, camp and defeat handling in `party_actions.cpp`.
They both use the same movement and collision code in `step_camera`.

The session also tracks daily hireling services, map refills and rewards.
Resolving an arena victory does not depend on drawing its result. The
[renderer](../rendering/software-rasterizer.md) draws the scene and interface
before the application sends the framebuffer to SDL3.

## World changes and saves

`GameSession` owns the current map, party, combat state and memories of
visited maps. When the party travels, the application prepares a destination.
`enter_map` checks the cost and restores the destination population before
charging the party or replacing the current map. A revisit can expire old
map memories. Loading a saved snapshot restores the recorded history.

`snapshot()` creates a detached `SaveState`. The save repository checks that
the serialized state round-trips, writes a temporary file alongside the
destination, checks the write and close, backs up the old slot and renames
the replacement into place. See [save recovery](../how-to/play.md#saving-in-the-world)
and [campaign persistence](campaign-completion.md).

Loaders share per-resource budgets in `src/core/io/resource_limits.hpp`.
The limits cover individual archives loaded into memory, decoded resources,
image dimensions and save files. They do not cap total process memory.

## Tests to start with

- `input_router` checks queued answers, key repeats, slot selection and confirmation.
- `game_session` checks frame-rate independence, failed travel, equipment
  swaps, daily services, saved progress and rewards.
- `map_memory` covers remembered maps and refill behavior.
- `save_repository` exercises slot selection, failed writes and backups.
- `startup_journey` checks that the title, loading and world states agree.

See [Build and test StarHaven](../how-to/build.md) for the commands.
