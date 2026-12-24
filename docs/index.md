---
title: "StarHaven documentation"
summary: "Entry point to StarHaven compatibility references, rendering explanations, and project documentation."
doc_type: index
status: verified
last_updated: 2026-12-24
tags:
  - starhaven
  - documentation
  - mm6
  - compatibility
---
# StarHaven Documentation

StarHaven is a portable, open-source compatibility engine for
**Might and Magic VI: The Mandate of Heaven**. It reads resources from a user's
legally obtained installation and does not distribute original game content.

The playable engine loads all outdoor and indoor maps with the game's art,
audio, interface, event scripts, combat, progression, services, travel, and
save systems. Compatibility claims remain evidence-tagged, and unresolved
behavior stays explicit in the open-question register.

## Explore the documentation

- [Build and test StarHaven](how-to/build.md) covers dependencies, builds,
  automated tests and installation checks.
- [Engine architecture](explanation/architecture.md) maps the source tree
  to a frame, a map transition and a save.
- [Campaign completion](explanation/campaign-completion.md) and
  [event-script coverage](explanation/event-script-coverage.md) describe
  what the tests establish and where gaps remain.
- [Follow the main quest](how-to/main-quest.md) covers travel, the council,
  the Oracle and the ending. It contains spoilers.
- [Play StarHaven](how-to/play.md) covers launch, installation recovery,
  party creation, saves and error messages.
- [LOD archives](formats/lod.md) and
  [Games.lod](formats/games-lod.md) describe the game's resource containers.
- [Outdoor maps](formats/odm.md), [terrain](formats/odm-terrain.md), and
  [model facets](formats/odm-model-facets.md) cover the outdoor world format.
- [Indoor maps](formats/blv.md) describe dungeon and building geometry.
- [Ground tiles](formats/dtile.md), [bitmaps](formats/bitmap.md), and
  [sprites](formats/sprite.md) cover visual resources.
- [VID containers](formats/vid.md) and
  [Smacker video](formats/smacker.md) document cinematics; the
  [texture frame table](formats/dtft.md) holds the walls that move.
- [Map event scripts](formats/map-events.md),
  [event tables](formats/event-tables.md) and the
  [design data tables](formats/text-tables.md) carry the quests, shops
  and monsters the engine runs on.
- [The monster table](formats/dmonlist.md), the
  [sprite frame table](formats/dsft.md) and the
  [sound table](formats/dsounds.md) give every monster its art, motion
  and voice. Their small siblings cover
  [chest graphics](formats/dchest.md), the
  [object descriptor table](formats/dobjlist.md),
  [overlay scaling](formats/doverlay.md), the
  [portrait frame table](formats/dpft.md) and the
  [decoration glow table](formats/dift.md).
- [Interface panels](formats/interface-panels.md),
  [portraits](formats/portraits.md) and the
  [paperdoll](formats/paperdoll.md) describe the screen furniture the
  interface wears.
- [Startup journey](explanation/startup-journey.md) separates the observed MM6
  launch contract from StarHaven's implementation and remaining gaps.
- [Software rasterizer](rendering/software-rasterizer.md) explains the
  rendering pipeline; [terrain texturing](rendering/terrain-coloring.md),
  [collision and movement](rendering/collision.md), and
  [performance measurements](rendering/performance.md) cover its major
  supporting systems.
- [Documentation standard](contributing/documentation-standard.md) defines the
  metadata, evidence, linking, and validation contract for these pages.

## Evidence status

The format documents distinguish **observed**, **inferred**, and **unknown**
claims. Specifications are written from compatibility research, and automated
tests use synthetic fixtures rather than copied game content.

The [open-question register](open-questions.md) gathers every historical
"Open questions" section, records the answers found, and keeps the remaining
evidence boundaries in one place.

## Project

Source code, build instructions, and contribution information are available in
the [StarHaven repository](https://github.com/kidoz/starhaven).
