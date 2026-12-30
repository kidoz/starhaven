---
title: "Game-screen panels in icons.lod"
summary: "Asset names, dimensions, and layout relationships for the Might and Magic VI game-screen frame."
doc_type: reference
status: verified
last_updated: 2026-12-30
tags:
  - mm6
  - interface
  - icons-lod
  - layout
---
# The game screen's panels (`icons.lod`, Might and Magic VI)

Status: **in use.** The pieces the game's main screen is built from, as they
ship in `icons.lod`, and how their own sizes pin the layout. Each claim is
tagged `observed`, `inferred`, or `unknown`.

## Scope

This page covers the main game-screen border, portrait bar, message strip,
resource gauges, and the asset dimensions that constrain their placement. It
does not define interactive screen behavior or every book and dialog screen.

## The pieces

| Entry | Size | What it is | Status |
| --- | ---: | --- | --- |
| `BORDER3` | 468x8 | strip across the top of the view | observed |
| `BORDER4` | 8x344 | strip down the view's left | observed |
| `Border1.pcx` | 172x339 | the right column: windows, book buttons, food and gold, four medallions | observed |
| `Border2.pcx` | 469x109 | the portrait bar: four oval seats | observed |
| `FOOTER` | 483x24 | the message strip along the bottom | observed |
| `TAP1` through `TAP4` | 172x142 | four sky and stone frames with compass and map cutouts | observed |
| `COMPASS` | 325x9 | repeating strip of compass bearings | observed |
| `MAPDIR1` through `MAPDIR8` | 7x7 | party direction arrows | observed |
| `Options`, `loadsave` | 460x344 | in-game menu and slot list | observed |
| `LSAVE640.PCX` | 640x480 | full-screen load list | observed |
| `HITSFULL` | 6x78 | the hit-point gauge, green | observed |
| `MANAFULL` | 6x78 | the mana gauge, blue | observed |

## Two of them are PCX in the same container

`Border1.pcx` and `Border2.pcx` wear the standard 48-byte image container
(see [`bitmap.md`](bitmap.md)) with zeroed width and height; the payload
inflates to a PCX file — magic `0x0A`, version 5, RLE rows, three planes of
8 bits, no palette. `observed` The other `.pcx`-named entries this install
carries are single-plane with the 768-byte palette at the PCX tail.
StarHaven reads both shapes in `src/core/image/pcx.cpp`.

## Adventure screen layout

The MM6 1.2 executable draws the **map above the books**. The manual's
adventure screen diagram on page 30 shows the same order. Origins below
use logical pixels from the top left. The observed framebuffer offsets
are in bytes, with two bytes per pixel and 640 pixels per row.

| MM6 panel | Origin | Evidence in MM6.exe (virtual addresses) |
| --- | --- | --- |
| Map and compass frame (`TAP`) | (468, 0) | `observed` at `0x417960`, destination offset `0x3a8` |
| Followers, books, resources and actions (`Border1.pcx`) | (468, 141) | `observed` at `0x417e8b`, offset `0x2c4a8`, size 172×339 |
| Message strip (`FOOTER`) | (0, 352) | `observed` at `0x41832d` and `0x418e50`, offset `0x6e000` |
| Party portraits (`Border2.pcx`) | (0, 371) | `observed` at `0x417eaa`, offset `0x73f00`, size 469×109 |

The first two panels overlap by one row. The original control registrations
at `0x418906`–`0x418d7d` put zoom at y=42, followers at y=149, books at
y=263 and action buttons at y=399. These are control coordinates. Highlight
images can have different origins. The message strip overlaps the top
five rows of the portrait panel.

The hour at party offset `+0xb0` selects `TAP3` at 05:00, `TAP2` from
06:00 through 19:59, `TAP1` at 20:00 and `TAP4` otherwise. `observed`
at `0x4183cc`–`0x41841d` and `0x417960`–`0x4179e4`. The cutouts use
pure green in `TAP1` and `TAP3` and pure red in `TAP2` and `TAP4`.

StarHaven uses these origins and hour bands. The 460×344 world viewport
starts at (8, 8). Shared panel and hit regions are defined in
`src/presentation/controls.hpp`. The draw order, hover art and status
text are in `src/presentation/ui.cpp`. Exact condition and buff
indicators remain under study.

The six button images align with `Options` in two columns at x = 10 and
234 and three rows at y = 152, 205 and 258, relative to the viewport.
The seven ruled rows of `loadsave` also appear in `LSAVE640.PCX` with an
offset of (90,68). `observed` StarHaven scrolls those rows through its
own nine slots. The original slot selection rules remain unknown.

## The portrait bar measures its own seats

`Border2.pcx`'s four dark ovals, measured from the decoded pixels, are 59
wide at the widest — exactly the portraits' width — spaced **113 pixels
apart with the first at x=22**, spanning rows 6..90 of the bar. Each paired gauge occupies one gold-capped recess to the
right of the portrait. `observed`

MM6 1.2 loads the gauge art at `0x41843a` onward. Its drawing routine
at `0x417c10` adds the four offsets at `0x4bd0fc` to x=93 for health
and x=102 for mana. The row lookup at `0x4cad14` gives y=383. The
horizontal offsets are 0, 113, 226 and **338**. `observed` On the
640×480 framebuffer, both six-pixel columns end at y=460 inclusive.
Health uses the 19-row `HITSQTR`, 40-row `HITSHALF` and 78-row
`HITSFULL` images, switching above 25% and 50%. StarHaven clips the
bottom of each image to the filled height and preserves a row for
positive values. The one-row minimum is an engine choice.

The character pages use `detbgrnd` at (8,8), the `fr_stats`, `fr_skill`,
`fr_inven` and `fr_award` inserts and five 64×32 controls. Their placement
is `inferred` from the background recesses. The inventory and equipment
list share one pack and [paperdoll](paperdoll.md). The party strip stays
visible on character, service and conversation screens.

## `0x52d0a8`: the loading screen

The routine at `0x434e50` — a member-by-member reset of six forty-byte records
based at `0x20`, `0x48`, `0x70`, `0x98`, `0xc0` and `0xe8` — is the one that
disproved the actor buff grid, and it was left unidentified. It is the
constructor of a **static object at `0x52d0a8`**: `0x434e30` sets `ecx` to it,
calls the reset, and hands `0x435060` to `atexit`.

What the object is, out of its own loader at `0x438c30`:

| offset | what |
| --- | --- |
| `+0x00`..`+0x07` | four words set to **122, 151, 449, 56** — the progress bar's rectangle |
| `+0x0a` | a byte counted up once per use |
| `+0x0c` | which of its two modes was asked for |
| `+0x10` | `loading.pcx` |
| `+0x38` | `womover.pcx` |
| `+0x60` | `demover.pcx` |
| `+0x88` | `womover2.pcx` |
| `+0xb0` | `demover2.pcx` |
| `+0xd8` | `"fireball"`, loaded as a sprite rather than a PCX |
| `+0x120` | `"bardata"`, in the other mode |
| `+0x34` | non-zero once loaded; the loader returns immediately if it is set |

So the forty-byte record is a **loaded-image slot** — `0x409e50` fills one from
a named PCX — and the six of them are the loading screen's pictures. `observed`

That is the gamble's stated risk landing exactly: a rendering structure with
no bearing on the game. What it buys is that the routine which broke the buff
grid is no longer an unknown standing behind that withdrawal, and that the
forty-byte image slot is a shape worth recognising elsewhere.
