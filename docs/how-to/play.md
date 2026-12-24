---
title: Play StarHaven
summary: Launch the engine, recover a missing installation, reach the title screen, shape a party, and save through the player journey.
doc_type: how-to
status: verified
last_updated: 2026-12-25
tags:
  - starhaven
  - player
  - launch
  - saves
  - mm6
---
# Play StarHaven

This guide walks the journey from launching the engine to standing in New
Sorpigal with a saved party, and explains what each recovery message means.
Everything here describes the engine's own behavior; the game's art, words and
world still belong to their rights holders.

## Prerequisites

- A [built engine](build.md). The commands below use the release build.
- Your own legally obtained MM6 installation, with `MM6.exe` and its `Data/`
  directory.

## Launch and first-run installation

```bash
./buildRelease/starhaven
```

With no arguments the engine opens on its own. The first launch asks for your
game folder in a 640x480 selection window; the folder is validated read-only
and the choice is remembered in the platform user-data directory, so later
launches skip the question.

If the folder does not validate, the screen says which requirement is missing
and lets you choose again or quit. The engine never writes into the game
install.

Command-line and scripted runs can point at an installation explicitly.

```bash
./buildRelease/starhaven --game-dir /path/to/your/MM6/install
export STARHAVEN_GAME_DIR=/path/to/your/MM6/install   # contains MM6.exe and Data/
```

## Opening movies

A normal launch plays the 3DO logo and then the intro, each once. Any key or
mouse click skips the reel on screen; one press per reel, and the next screen
is the same whether a reel played, was skipped, or was missing. A reel that is
unavailable or cannot be decoded shows a short warning ("is unavailable;
continuing.") and the journey continues.

`--no-movies` goes straight from launch to the title screen. It is a
development and accessibility option and changes nothing about saves or game
state.

## The title screen

Four stone plates hang on the sky at the painting's right edge, top to
bottom: **New**, **Load**, **Credits** and **Exit**.

- `←` `→` `↑` `↓` move the highlighted plate; `Enter` activates it. A gold
  border marks the focus.
- `N`, `L`, `C` choose New, Load and Credits directly; `Esc` exits the game.
- The mouse clicks a plate directly.

**Credits** plays the credits reel and returns to the title. **Exit** quits.

## Party creation

**New** opens the creation hall with four seats and a default dealt party.

- Click a seat or press `1`–`4` to choose a character. The arrows beside a
  portrait change the face. The buttons along the top act on the chosen seat.
- `C` cycles the class, `F` the face, `N` deals a new name.
- `R` rerolls the seven attributes (the rolls are the engine's own).
- `Enter` begins the journey when every seat is complete. Until then a message
  under the controls explains what is missing, and the world does not open.
- `Esc` returns to the title and discards the draft.

Confirming hands the party to the loading boundary exactly as a saved game is
handed over.

## Save selection and loading

**Load** opens the nine save slots. Each row shows the saved map and day for a
valid save, or its status: `empty`, `corrupt`, `unsupported`, or
`missing map` with the file the save asks for.

- `↑` `↓` move the selection, `1`–`9` jump to a slot.
- `Enter` or the **Load** button opens the chosen slot; `Esc` or **Back**
  returns to the title.
- The mouse clicks rows and buttons directly.

The slot list refreshes every time the screen opens.

A corrupt slot leaves the remaining slots available. This engine reads complete
StarHaven saves from versions 1–9 and writes version 9. Keep a copy of older
saves if you plan to use them with an earlier engine build.

## The loading screen

Opening a world — new or loaded — shows the game's own `loading.pcx` with a
progress rectangle and the name of the step under way (the maps' memory, the
world, the party). The world appears only after every step succeeds; until
then nothing of it is rendered, simulated, or saved. Map music starts when the
world is live.

## Explore and talk

Move with `W A S D` and look with the mouse. Aim at a nearby door, object
or enemy and press `Space` to interact or strike. At a counter press `T`
to talk, use the left and right arrows to change speakers, and choose a
numbered topic. Press `T` again to return to the counter or `B` to leave.

Outdoors, press `G` and choose a numbered destination. Each crossing takes
five days and costs no gold. Press `Esc` to cancel. The
[main quest guide](main-quest.md) has a region grid and story spoilers.

## Fight in real time or in turns

Press `Enter` in the world to switch combat modes. In real time the party
recovers between swings as time passes. Opening a menu or conversation
pauses movement and combat. Releasing the pointer in the world leaves
combat running.

In turn mode, aim and press `Space` to strike. A hit or miss advances
one round. If the hourglass shows **Recover**, another press of `Space`
spends a round recovering. Doors and switches still take priority. To
let enemies move without attacking, press `.` or click **Wait** or
**Recover** with the pointer released. The inspection panel shows a
monster's current and maximum HP. A retreating enemy may leave melee
range even while its health bar remains visible.

Use the opening second of an encounter to turn, move or switch to turn
mode. Enemies stagger their first attacks. Archers can hold their distance,
and a hit interrupts an enemy's movement while it flinches. Follow a
retreating enemy or use a ranged weapon. Walls, closed doors and ridges
can block attacks in either direction. Move until you can see the target's
torso.

After a party defeat, a week passes and each member wakes with one hit
point. StarHaven uses the last town on the party's list. If the list is
empty or that town is the current region, the party returns to New
Sorpigal. If the destination cannot load, the party moves to the local
starting point.

## Use the mouse and menus

Press `M` or right-click in the world to release the pointer. Click a portrait
for a character sheet, a book or medallion for its screen, or a button along
the bottom for packs, spells, travel and conversation. Use **Look**, `M` or
right-click to resume looking around. Opening a panel from the keyboard also
releases the pointer. Right-click or press `Esc` to back out of a panel.
**In the world, `Esc` quits the game.**

- **Party.** Press `C` or click a portrait. Pick a member and a tab. On
  **Skills**, click a numbered skill to spend points. The wheel changes tabs.
- **Pack.** Press `I` and click an item or move the selection with the arrows.
  **Equip** and **Use** act on that item. **Mix** pairs the selected potion
  with the first other eligible item. On **Equipment**, click a worn item to
  return it to the pack. If it won't fit, it stays equipped. Modifiers,
  damage and remaining wand charges stay with the item.
- **Spells.** Press `B`, choose a caster and school, then click a spell or use
  the wheel to select it. Check its cost and description before choosing
  **Ready**. Press `H` in the world to cast.
- **Shops and conversations.** Press `Tab` for nearby establishments. Use the
  wheel or page buttons, then click a row or press `1`–`9` on that page.
  At a counter, select merchandise before buying. Click speakers and topics
  to talk. The wheel changes speakers. Text answers still use the keyboard.
- **Display.** Resize the window or use the rightmost medallion to change
  scale or toggle fullscreen. `F11` toggles fullscreen. Start with `--scale 1`
  through `--scale 6` to set the initial size. The default is 2×. The game
  uses whole multiples of 640 × 480 with margins when needed.

## Saving in the world

- `F5` writes the current slot.
- `F6` turns to the next slot and reports what it holds.
- `F9` loads the current slot: the same map, the party, the position and the
  world's memory as saved.

Slot 1 uses `starhaven.save` in the user settings directory. Slots 2–9 use
`starhaven-2.save` through `starhaven-9.save`. If slot 1 is absent there, the
game also looks for `starhaven.save` in the working directory.

F5 verifies the new file before replacing a slot. When replacing an existing
file in the settings directory, it keeps the previous file with a `.bak`
suffix. To recover it, close the game, move the current file somewhere safe,
then copy the backup to the original name, for example `starhaven.save.bak`
to `starhaven.save`. Open **Load** and check the map and day.

## Recovery messages

Every failure before play is recoverable; nothing silently starts a new party
or exposes a half-built world.

| Message | Meaning | Way out |
| --- | --- | --- |
| `Empty slot` | The slot holds no save. | Choose another slot or go Back. |
| `Not a StarHaven save` | The file is not this engine's save format. | Choose another slot or go Back. |
| `Unsupported save version N` | The save was written by another engine version. | Choose another slot or go Back. |
| `Save data is corrupt` | The file parsed but failed its checks. | Choose another slot or go Back. |
| `Map is not present in this installation` | The save names a map the install lacks; the row shows which. | Choose another slot or go Back. |
| `The map could not be opened. Choose another slot or Back.` | The save validated but its world refused to open. | The current session is untouched; try another slot. |
| `The world could not be opened. Press Enter to try again.` | A new game's world refused to open. | The draft is intact; `Enter` retries, `Esc` keeps it and returns to the title. |

## Verify the journey

The optional acceptance run skips the movies, starts a party, walks,
checks that Enter in the directory leaves combat mode unchanged, waits
one round in turn mode, switches back to real time, saves and reloads. From New Sorpigal the first run also travels to
Castle Ironfist and changes speakers after saving. The second run loads
the original slot. Each step prints its result.

```bash
just smoke                                  # uses STARHAVEN_GAME_DIR
just smoke --game-dir /path/to/your/MM6/install
```

Both legs of `just smoke` share a temporary profile that the runner removes
afterwards. Direct runs with `--smoke-new` and `--smoke-load` use a separate
`acceptance` directory and never fall back to the player's working-directory save.

## See also

- [Startup journey](../explanation/startup-journey.md) — the compatibility
  evidence behind the journey, tagged `observed`, `inferred` or `unknown`.
- [Build and test](build.md) covers developer flags and inspection tools.
- [Campaign completion](../explanation/campaign-completion.md) — what the journal
  percentage measures and how older saves affect its history.
