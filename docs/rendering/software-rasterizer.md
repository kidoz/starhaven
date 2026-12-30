---
title: "Software rasterizer"
summary: "Architecture, depth convention, scene pipeline, and SDL3 presentation path of the StarHaven software renderer."
doc_type: explanation
status: verified
last_updated: 2026-12-30
source_files:
  - src/core/render/math3d.hpp
  - src/core/render/rasterizer.cpp
  - src/core/render/scene.cpp
  - src/application/game_loop.cpp
  - src/presentation/world.cpp
  - src/game/simulation.cpp
  - src/game/simulation.hpp
  - src/presentation/world.cpp
  - src/presentation/environment.hpp
  - src/presentation/views.hpp
  - src/presentation/ui.cpp
  - src/presentation/services.cpp
tags:
  - rendering
  - software-rasterizer
  - sdl3
  - graphics
---
# Software rasterizer

StarHaven draws the 3D world with a CPU software rasterizer and has no OpenGL
or other GPU rendering dependency. The renderer writes RGBA color and
normalized depth buffers, while SDL3 presents the completed color buffer in a
streaming texture. Outdoor terrain, model geometry, indoor faces, sprites,
lighting, and depth-aware overlays share this path.

## Architecture

- `src/core/render/math3d.hpp` provides fixed-size vectors, matrices,
  perspective projection, camera orientation, and renderer-space helpers.
- `src/core/render/rasterizer.{hpp,cpp}` owns the RGBA framebuffer, the
  `[0,1]` depth buffer, triangle clipping, flat and textured triangle
  rasterization, and debug primitives.
- `src/core/render/scene.{hpp,cpp}` converts world-space triangles and
  billboards into the rasterizer's clipped, projected inputs for one camera.
- `src/core/render/terrain_mesh.{hpp,cpp}` turns the 128×128 outdoor height
  grid into indexed triangles with normals, texture coordinates, and tile ids.
- `src/presentation/` draws world geometry, services and interface layers.
- `src/application/game_loop.cpp` samples input, advances the active session,
  orders drawing and presents the framebuffer through SDL3.

## Depth convention

`mat4_perspective` maps view-space depth from the near and far planes to NDC
`z ∈ [0,1]`, with zero at the near plane and one at the far plane. The depth
buffer is cleared to `1.0`; a fragment passes when its interpolated NDC depth
is less than the stored value. `clip_near` clips view-space triangles before
projection so the renderer never divides geometry behind the camera by a
non-positive clip-space `w`.

When two vertices survive near clipping, the renderer keeps them in cyclic
order and triangulates the resulting quadrilateral. Both triangle paths
accept either winding when culling is disabled. Texture coordinates and
vertex lighting use perspective-correct interpolation. The rasterizer
interpolates each attribute divided by `w`, then divides by the interpolated
reciprocal of `w` at each fragment.

Gameplay uses a 460 × 344 world viewport at (8, 8) inside a 640 × 480
framebuffer. Projection, depth tests, labels, and the sky use the same
viewport. North is positive Z and east is positive X. Swapping the map
height and north axes reverses handedness. The horizontal view row,
billboard direction and triangle winding account for this. A single
projection drives screen coordinates, culling, terrain sampling and
pointer rays. The interface uses the entire framebuffer.

The default lens has a 60° vertical field and a forward ray at (238, 180).
The outdoor lens uses 47° and (238, 160). These are estimates based on the
spacing and height of the posts in the [New Sorpigal gate view](https://oubliette37.com/2025/08/08/might-and-magic-vi-guide-to-newcomers/).
The centered sign spans about 72 pixels. Decorations use their sprite
frame scale directly. Outdoor walls receive 55% ambient light and up to
45% directional light, scaled by the hour. The lens, light mix, sky and
haze still need a native capture with a known camera pose for validation.

## Frame pipeline

Interactive play uses a monotonic clock and fixed 1/60-second simulation
steps. A frame can run zero or several steps. Catch-up stops at 250 ms,
and opening a panel pauses movement and combat. Returning to the world
discards the paused interval. Explicit actions such as resting can still
advance game time. Smoke runs and screenshots use one step per active
frame. Screenshots derive
animation time from the frame number at 60 Hz. Interactive frames sample
the clock once for all animation and display timers. The session settles
rewards independently of whether the HUD is visible.

For each visible game frame the application

1. Updates the camera and calls `SceneRenderer::begin` to clear color and depth.
2. Draws terrain and model facets outdoors, then samples the sky wherever
   depth is clear. Indoor maps draw their face geometry instead.
3. Draws camera-facing decorations, actors, objects and launched sprites.
4. Outdoors, reconstructs view depth for opaque pixels and smoothly blends
   them toward the horizon color between 1,800 and 18,000 world units.
   Opacity tops out at 82%. The pass preserves depth and skips the sky.
5. Draws temporary particle points, depth-tested labels and world overlays,
   then the game frame, party strip, books and dialogs.
6. Quantizes the composited framebuffer to RGB565 precision and replicates
   the high bits to expand each channel to eight bits. Both PPM capture
   and SDL presentation use those pixels.

World geometry is near-clipped, projected, depth-tested, and shaded through
`SceneRenderer::draw_triangle`. Alpha-zero textured fragments do not write
color or depth, which preserves cut-out foliage, fences, and sprite
silhouettes.

## Textures and lighting

Outdoor tile ids resolve to real ground textures through
[`DTILE.BIN`](../formats/dtile.md). Outdoor model facets and indoor faces use
their decoded texture names, and sprite-frame tables select directional
billboards. Texture samples are modulated by daylight, the outdoor sun, indoor
static lights, or per-object brightness before the fragment reaches the color
buffer.

When the eye is within the rendered height of a tree, the tree fades
over the last 256 units outside its collision radius. Trees with events
remain visible. The renderer draws faded trees from farthest to nearest
after opaque sprites and blends only fragments that pass the depth test.
The two triangles of a fading billboard share an edge with a single owner
so that the diagonal blends once. The Mire scene in `tools/render_check.py`
checks that the close trunk leaves landscape detail visible.

The sky uses the world ray through each pixel center. Its horizontal
coordinate repeats four times around the horizon. The vertical coordinate
uses the normalized ray height, keeping the poles at the image edges.
The sky texture blends toward the clock-dependent haze color at the horizon.

Outdoor sprites follow daylight. Indoors, the engine samples static lights
at map vertices and face centers on load. Each corner receives 75% of its
vertex sample and 25% of the average center sample from the visible faces
sharing that vertex. Both sides of an edge interpolate the same brightness.
Moving sprites sample the same lights at their centers. Launched effects stay bright. The blend weights,
linear falloff and ambient levels are StarHaven design choices.

Actor movement selects the walk cycle by displacement. Idle and walking
cycles use stable offsets per actor. Wincing and death start at frame zero
and stop at the last frame. Restored corpses start on that last frame.
Projectiles use their own age and impact sprites play once over 0.4 seconds.

If an outdoor installation cannot resolve any ground tiles, the loader
substitutes generated checker textures so geometry and UV behavior remain
testable without proprietary fixtures. The fallback boundary is described in
[terrain texturing](terrain-coloring.md).

## Depth-aware overlays

`SceneRenderer::draw_point` draws a full-color world point into one internal
framebuffer pixel after projection and frustum checks. It tests the scene depth
without writing depth, so opaque geometry and billboards occlude the point.
It performs no lighting, texture lookup or fading. Event-created IDs 1000,
1050/1051, 2081, 2100/2101 and 8080/8081 use this path for colored trails and the
1050/2100 impact bursts.
ID 1000 retains its zero-scale billboard.
Particle simulation follows the
[temporary-object lifecycle](../formats/map-events.md#temporary-object-lifecycle),
including its explicit fixed-cadence and independent-RNG policies.

`Framebuffer::depth()` and `depth_at(x, y)` expose the same `[0,1]` NDC
depth reported by `SceneRenderer::project_point`. Labels and inspection
panels compare their projected anchor against the existing depth, with a small
tolerance for the billboard that owns the label. As a result, an annotation is
suppressed when nearer world geometry already occupies that pixel.

## Window and pointer coordinates

SDL presents the 640 × 480 framebuffer with nearest-neighbor sampling and
integer scaling. The window can resize or go fullscreen. SDL converts pointer
events back to logical pixels. The active panel registers its controls as it
draws them. The last painted matching region receives the click. A panel
change invalidates the previous panel's regions.

## Portability boundary

SDL3 creates the window, accepts input, streams audio, and presents the
CPU-filled texture; SDL3 does not rasterize the 3D scene. Rendering behavior is
therefore controlled by portable C++20 code and covered by synthetic unit tests
under `tests/test_math3d.cpp`, `tests/test_rasterizer.cpp`,
`tests/test_scene.cpp`, `tests/test_texture.cpp`, and
`tests/test_terrain_mesh.cpp`.
