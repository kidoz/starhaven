---
title: Play StarHaven
summary: Launch the engine, recover a missing installation, reach the title screen, shape a party, and save through the player journey.
doc_type: how-to
status: verified
last_updated: 2026-12-31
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

A normal launch plays the 3DO logo, the JVC reel when installed, and
the introduction. Press **Escape** to skip all remaining opening videos
straight to the title screen (matching the native 1.2 behavior observed
under Sikarugir Wine). Pressing another key or clicking skips the current
reel. Holding Escape does not select a title choice. Missing JVC media is
silently bypassed. Other missing or damaged videos show a brief warning and
startup continues in the same window.

`--no-movies` goes straight from launch to the title screen. It is a
development and accessibility option and changes nothing about saves or game
state.

## The title screen

Four stone plates hang on the sky at the painting's right edge, top to
bottom: **New**, **Load**, **Credits** and **Exit**.

- Move the pointer over a plate or use the arrow keys to highlight it.
  Click or press `Enter` to activate it.
- `N`, `L`, `C` choose New, Load and Credits directly; `Esc` exits the game.

**Credits** plays the credits reel and returns to the title. **Exit** quits.

## Party creation

**New** opens the scrolling story. Press Space to finish the scroll.
The two buttons work immediately. Click one, use the arrows and Enter,
or use its shortcut.

- **Quick Start** (`Q`) takes the preset party straight to New Sorpigal.
- **Create Party** (`C`) opens four editable seats with 50 points to spend.
  Choose **Reset** (`R`) to start allocation over or **Preset** (`P`) to
  edit the Quick Start party. Press Enter or click the check mark to begin.
- Escape returns from the editor to the story, then to the title.

In the editor you can change each member using these controls.

- Click a seat or press `1`–`4`. Use the portrait arrows or `F` for the
  face. Click the name or press `N` to type up to 12 printable ASCII
  characters. Press `Enter` to accept or `Esc` to restore the name.
- Pick a class at bottom left or cycle with `C`. A class change resets that
  member's attributes and skills. If the point counter goes negative,
  lower attributes to cover the difference. Pick two more skills from the
  grid beside the classes. Click a green skill again to remove it.
- Select an attribute by clicking or with ↑ and ↓. Use the minus and
  plus buttons or keys to spend all 50 shared points. The counter shows
  points left. Hold the right button over a stat, class or skill for help.
- `Esc` outside the name editor discards the draft.

The party starts at 09:00 facing the gate of New Sorpigal. Open each pack
with `I`, choose the member and equip the starting gear with `E`. Use `U`
on a spellbook to study it. The reader needs the corresponding magic skill.
Open the spell book with `B`, select the spell and press Enter to ready it.
In normal pointer mode press `S` to cast. Try Torch Light from the
sorcerer’s Fire book indoors or Wizard Eye from the archer’s Air book
to reveal nearby actors on the map.

## Save selection and loading

**Load** lists nine StarHaven save slots, seven at a time. Click a row,
use the mouse wheel or press `↑` and `↓` to select a slot. Press `1`–`9`
to jump directly. The right pane shows the selected map and day or explains
why the slot cannot load.

Click the check mark or press `Enter` to load. Click the cross, right-click
or press `Esc` to return to the previous menu. The list refreshes each
time it opens. Browsing leaves your quick-save slot unchanged.

A corrupt slot leaves the remaining slots available. This engine reads complete
StarHaven saves from versions 1–9 and writes version 9. Keep a copy of older
saves if you plan to use them with an earlier engine build.

## The loading screen

Starting a new party or loading from the title shows `loading.pcx` with a
progress rectangle and the name of the step under way (the maps' memory, the
world, the party). The world appears only after every step succeeds; until
then nothing of it is rendered, simulated, or saved. Map music starts when the
world is live.

## Explore and talk

Walk with ↑ and ↓, turn with ← and →, and hold `Ctrl` while turning to
sidestep. Use `Page Up`, `Page Down` and `Home` to look up, down and level.
Click a nearby door, item, character or enemy to interact. `Space` acts
straight ahead. Press `A` to attack and `S` to cast a readied spell.
`F2` toggles mouse look with `W A S D` movement. In that mode `A` and `S`
move the party. Use `F2` again to return to the free pointer.

At a counter press `T`
to talk, use the left and right arrows to change speakers, and choose a
numbered topic. Press `T` again to return to the counter or `B` to leave.

Outdoors, press `G` and choose a numbered destination. Each crossing takes
five days and costs no gold. Press `Esc` to cancel. The
[main quest guide](main-quest.md) has a region grid and story spoilers.

## Fight in real time or in turns

Press `Enter` in the world to switch combat modes. In real time the party
recovers between swings as time passes. Opening a menu or conversation
pauses movement and combat. The free pointer leaves combat running.

In turn mode you can turn but cannot walk. Aim and press `Space` to strike. A hit or miss advances
one round. If the party is recovering, another press of `Space`
spends a round recovering. Doors and switches still take priority. To
let enemies move without attacking, press `.` or click the hourglass. The inspection panel shows a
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

Hold the right button over a world target to inspect it. Click a portrait
for a character sheet. The books open quests (`Q`), notes (`N`), map (`M`)
and calendar. The medallions open spells (`C` or `B`), rest (`R`), quick
reference (`Z`) and the game menu. Right-click or press `Esc` to leave a panel.

**In the world, press `Esc` or click the rightmost medallion to pause.**
Click a choice or use the arrow keys and `Enter`. The menu also accepts
`R` for Resume, `C` for Controls, `N` for New Game, `L` for Load Game,
`S` for Save Game and `Q` for Quit. New Game and Quit ask for confirmation.
Use the check mark or `Y` to confirm and the cross or `Esc` to cancel.
Press `Esc` at the main pause menu to resume.

The north-up map is above the followers. Use minus and plus to zoom.
Hover over the strip below the followers for the day and time, a portrait
for health and spell points, or a button for its action. The line above
the party shows the result.

- **Party.** Click a portrait. The five gold buttons open statistics,
  skills, inventory and awards, then close the sheet. Use the wheel to
  change pages. Click a skill to spend points or choose another portrait
  to switch members.
- **Pack.** Press `I` and click an item or move the selection with the arrows.
  **Equip** and **Use** act on that item. **Mix** pairs the selected potion
  with the first other eligible item. Click the paperdoll or **Worn**,
  then click a worn item to return it to the pack. If it won't fit, it stays equipped. Modifiers,
  damage and remaining wand charges stay with the item.
- **Spells.** Press `B`, choose a caster and school, then click a spell or use
  the wheel to select it. Check its cost and description before choosing
  **Ready**. Press `S` or Ctrl-click to cast it. `H` offers automatic spell selection.
- **Shops and conversations.** Press `Tab` for nearby establishments. Use the
  wheel or page buttons, then click a row or press `1`–`9` on that page.
  At a counter, select merchandise before buying. Click speakers and topics
  to talk. The arrows beside a portrait and the wheel change speakers.
  **Back** returns to the room and **Leave** returns to the world.
  At A Lonely Knight, choose a service below Dirk or click one of the
  guests. Renting a room rests the party without using food. Buying food
  adds a day of provisions. A drink makes one party member drunk, and
  tipping the innkeeper buys news. Text answers still use the keyboard.
- **Display.** Resize the window or choose **Controls** in the pause menu to change
  scale or toggle fullscreen. `F11` toggles fullscreen. Start with `--scale 1`
  through `--scale 6` to set the initial size. The default is 2×. The game
  uses whole multiples of 640 × 480 with margins when needed.

## Saving in the world

Choose **Save Game** from the pause menu, select a slot and press `Enter`
or click the check mark. Replacing an occupied slot requires confirmation.
**Load Game** restores the selected party directly. A successful save or
load sets the slot for the shortcuts below.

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

A failed slot or party confirmation leaves the current screen available for another choice.

| Message | Meaning | Way out |
| --- | --- | --- |
| `Check the installed party and item data.` | Quick Start could not build the starting party. | Check the game data folder or choose Create Party. |
| `Empty slot` | The slot holds no save. | Choose another slot or go Back. |
| `Not a StarHaven save` | The file is not this engine's save format. | Choose another slot or go Back. |
| `Unsupported save version N` | The save was written by another engine version. | Choose another slot or go Back. |
| `Save data is corrupt` | The file parsed but failed its checks. | Choose another slot or go Back. |
| `Map is not present in this installation` | The save names a map the install lacks; the details show which. | Choose another slot or go Back. |
| `The map could not be opened. Choose another slot or Back.` | The save validated but its world refused to open. | The current session is untouched; try another slot. |
| `The world could not be opened. Press Enter to try again.` | A new game's world refused to open. | The draft is intact; `Enter` retries, `Esc` discards it and returns to the previous menu. |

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
