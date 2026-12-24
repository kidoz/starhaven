---
title: "Collision and movement"
summary: "Engine-side collision queries, swept movement, controls, and known limitations for StarHaven map traversal."
doc_type: explanation
status: partial
last_updated: 2026-12-25
tags:
  - rendering
  - collision
  - movement
  - engine
---
# Collision and movement

How the walkers turn decoded map geometry into something you move through
rather than fly past. This is engine design, not a format specification: no
reverse engineering is involved, and none of the constants come from the game.

## What it is built from

`CollisionWorld` (`src/core/world/collision.{hpp,cpp}`) holds convex polygons in
renderer axes, each with the plane its format already provides:

- **Indoor**: every `.blv` face except those flagged invisible — the portals,
  which are boundaries between rooms rather than walls. Drawing or colliding
  with them would seal every doorway.
- **Outdoor**: every model facet. Terrain is *not* added as polygons; the
  heightfield is sampled directly, which is both cheaper and exact.

Both formats' planes were verified by the `normal · v + distance ≈ 0` check
during decoding, so the collision world inherits geometry already known to be
consistent.

## Queries

`floor_below` casts a vertical line and returns the **highest** surface at or
below the player. Highest rather than first is what keeps a walkway over a pit
from dropping the player through it.

`slide` moves a vertical cylinder and pushes it out of any wall it would end up
inside, along the wall's normal. Pushing along the normal is what produces
sliding: motion parallel to a wall survives, only the component into it is
removed. Two probe heights (knee and shoulder) mean a low sill and a high beam
both register, and up to four passes let a corner push out of both walls.

Faces are one-sided, so a wall only blocks a player who was **in front of it at
the start of the step**. That test doubles as tunnelling protection: the
signed distance at the destination alone cannot distinguish "just short of a
wall" from "already through it", but comparing against the start position can.

Queries are brute force over every polygon — a few thousand per level. That is
far cheaper than the rasterization already happening each frame, and it avoids
coupling collision behavior to the indoor BSP or sector-based render culling.

## Movement

Per frame: horizontal intent, then collision, then gravity. Keeping them
separate is what lets a blocked step still slide.

Player proportions, in MM6 world units (a terrain cell is 512 across):

| Constant | Value | Why |
| --- | --- | --- |
| body radius | 64 | under a third of a cell, so doorways are passable |
| body height | 192 | fits the 256-unit chamber at Castle Alamos |
| eye height | 160 | keeps the crystal in sight below the ceiling |
| step height | 96 | stairs and kerbs this tall are walked up, not blocked |
| gravity | −2400 /s² | tuned for the scale, not taken from the game |

These are engine choices, chosen to feel right at MM6's scale. The original's
values are unknown.

Indoor floors can lie below zero. Only outdoor movement adds a
[terrain surface](../formats/odm-terrain.md) to the polygon query.
Over a gap in an indoor mesh the party keeps its last foot height.

## Where this lives

`CollisionWorld` in `src/core/world/` owns polygon and terrain queries.
`src/game/spatial.hpp` defines body dimensions, sight lines and decoration
clearance. The player movement step lives in `src/game/player.hpp`. The
live simulation in `src/game/simulation.cpp` supplies the map's obstacles.

Rendering is shared too: `render::SceneRenderer` owns the transform, near-clip
and projection sequence, and `assets::AssetCache` resolves texture and sprite
names through the archives. Both walkers were carrying their own copy of each
before that.

## Controls

Mouse-look uses SDL's relative mouse mode, enabled only when there is a window
to capture — the screenshot path leaves it off. `--fly` restores the old
free camera with no gravity or collision, which is still the easier way to
inspect a level from outside.

## Screenshots settle first

Both walkers simulate 90 frames before writing a capture. A frame-one
screenshot shows the camera wherever `--pos` put it, which is usually mid-air
and misrepresents where a player actually stands.

## Terrain has a rise limit

Each horizontal movement piece checks the sampled terrain against the
party's foot height plus the 96-unit step allowance. This limits how far
the terrain can rise ahead of the camera on a sustained uphill run. If
the ground already exceeds that allowance, the player can still move
level or downhill. A blocked diagonal is retried along each
axis so the party can walk alongside a cliff.

## The step up is smoothed

Arriving on a ledge raises the feet at `kStepRate` — 600 units per second, so a
96-unit stair takes about a sixth of a second. Falling is unaffected: gravity
has already moved the feet down by the time this runs, and it only ever moves
them up.

## The body is swept

A move is divided into pieces no longer than half a body radius and collided
piece by piece. Testing only the endpoints lets a fast step straddle a thin
wall completely: at 20,000 units per second a single frame covers 333 units,
which is wider than most walls are thick.

## Scenery and combat

The party and nearby monsters slide around active, blocking decorations
using the [descriptor dimensions](../formats/odm-decorations.md). Actors
at different heights only push each other apart if their bodies overlap
vertically. An old save inside a trunk can move out without a camera jump.
The [renderer](software-rasterizer.md#textures-and-lighting) fades nearby
trees separately from collision.

StarHaven checks the line from the party's eye to the middle of the
actor's body against terrain and collision polygons. Aiming and incoming
attacks check the current geometry, including moving doors. Pursuing
monsters refresh their view every quarter second. A blocked attacker
retries after 0.2 seconds. On first clear contact in range, hostile actors
wait 1.0 to 1.8 simulation seconds according to their index. Subsequent
attacks use the table's recovery time.

A melee pursuer closes to 200 units. Missile users stop closing within
1,024 units. A fleeing monster stops retreating at 750 units. One turn
uses multiple movement pieces to avoid skipping a trunk. An enemy that
meets a trunk head-on tries a sideways step. These distances and timings
are StarHaven choices. The synthetic checks are in `tests/test_monster_ai.cpp`,
`tests/test_combat.cpp`, `tests/test_collision.cpp` and `tests/test_game_session.cpp`.

## Known limitations

- A terrain spike narrower than a movement piece can fall between samples.
- Only horizontal movement is swept.
- Sight checks use solid geometry and terrain. Decorative sprites provide
  no cover. Local steering can still get stuck in a concave obstacle.

## Bounds, and who gets tested

Each polygon keeps its own bounding box, and a sweep dismisses a polygon by
comparing boxes before touching its plane. The box has to cover the **whole
step**, start and end: the one-sided plane test is what stops a fast step from
tunnelling, and dismissing a wall the destination has already passed through
brings the tunnelling back. A test caught exactly that.

Monsters use the same sweep, with one restriction: only those within 6,000
units of the party are swept against the level at all. On Mire of the Damned —
408 monsters against 3,062 polygons — sweeping all of them costs **5.2 ms per
update**, a third of a frame at sixty; sweeping the ones near the party costs
**0.21 ms**. A monster that drifts into a wall while the party is elsewhere is
pushed out on the step after they come near. `inferred`, and a trade rather
than a finding.
