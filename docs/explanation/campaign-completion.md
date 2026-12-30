---
title: Campaign completion
summary: How StarHaven records quest resolutions and measures its frozen journal manifest across saves.
doc_type: explanation
status: partial
last_updated: 2026-12-30
source_files:
  - src/game/campaign.cpp
  - tools/campaign.cpp
  - tools/campaign_route.cpp
  - src/game/party_actions.cpp
  - src/game/completion.cpp
  - src/game/script_walk.hpp
  - src/game/save.cpp
  - src/game/map_memory.cpp
  - src/game/game_session.cpp
  - src/game/world_transition.cpp
  - tests/test_game_session.cpp
  - tests/test_map_memory.cpp
  - tests/test_completion.cpp
  - tools/completion_census.cpp
tags:
  - quests
  - completion
  - saves
  - evidence
---
# Campaign completion

StarHaven measures a manifest of 52 journal quests, 58 script-granted awards
and 93 chronicle notes. Its percentage is an engine-defined journal measure,
not proof of a complete MM6 playthrough or an original-game percentage.

## Active assignments and resolutions

Quest bits describe active journal entries. The opening assignment sets bit 81;
the first delivery clears 81 and sets 82. Counting set bits therefore counts
assignments and loses progress when those assignments finish. This transition
is `observed` by `evt_info --arc`.

Every one of the 52 journal rows has a quest-bit clear operation in the
shipped scripts (`observed` by `completion_census`). StarHaven records a
resolution when execution actually reaches that operation. It keeps the
resolved bit in a separate set, even when a later assignment changes the active
journal. Reaching the clear counts even if the party obtained the objective
before accepting the assignment. Repeating it counts only once.

Treating these executed clears as quest resolutions is `inferred` engine
policy. A static census alone does not establish reachability, reward delivery,
or full campaign compatibility. The [event census](event-script-coverage.md) distinguishes
original default paths, short records and partial runtime support.

## What the percentage includes

The auditor counts resolved quest IDs, held award IDs and collected chronicle
IDs against the frozen manifest. Active quest bits are never supplied as
completed quests. The total is the sum of the three categories, with the
percentage rounded down. Non-manifest IDs do not contribute.

Promotions, arena services, bounty lifecycles, traversal and presentation are
not independent categories in this manifest. A 100% journal value does not
certify these systems or replace the planned campaign acceptance run.

## Persistence and older saves

Version-2 StarHaven saves record resolution history and disabled events,
namespaced by script. An event disabled in one map does not disable the same
number in another map or in `GLOBAL.EVT`.

Version 3 additionally preserves per-map decoration changes from
[opcode 13](../formats/map-events.md#opcode-13-changes-a-placed-decoration).
Version-1 and version-2 saves remain readable, with no decoration overrides.

Version 4 additionally preserves script reward instances waiting for pack
space, the opcode-41 generator seed, and its artifact-found flags.
The next reward therefore continues the saved random sequence. Versions 1–3
remain readable with an empty waiting list and the default script seed; they
cannot recover rewards skipped by older engines. The required `scriptitems`
record and each `reward` record are validated before a load changes state.

Version 5 additionally records the current event byte of a decoration changed
by [opcode 42](../formats/map-events.md#opcode-42-changes-the-current-decorations-event),
alongside its descriptor and visibility. Versions 1–4 remain readable.
The map namespace and placement index keep one used object from changing another.

Version 6 additionally preserves indoor face attributes and textures after
scripted changes. Collision and per-face texture animation are restored with the
map; versions 1–5 remain readable without inferring changes absent from the save.

Version 7 additionally preserves persistent opcode-34 loot per remembered map,
including motion and random state. Picked-up spawned loot stays absent; full
packs leave it in the saved world. Versions 1–6 load with empty spawned-loot
state. See [persistent event loot](../formats/map-events.md#persistent-event-loot).

Version 8 records the world gate, picture changes and group flag masks.

Version 9 records collected map objects by their original placement index.
It stores the population seed, summons and next refill day so that the engine
can rebuild the same population before applying defeated actor indices. A
revisit after the map memory expires restores the original placements and
population. A monster refill during a stay leaves collected items alone. Loading a
snapshot restores its saved day and map history.

The campaign also retains time awake, portal use, bounty progress, arena
state and event random state. Earlier saves use defaults for data they never
recorded. The engine cannot reconstruct which loose objects were collected
before a version 1–8 save was written.

[Opcode 33](../formats/map-events.md#opcode-33-displays-a-message-and-suspends-the-event)
pauses an event for modal text. Save/load shortcuts are held until dismissal;
the continuation is transient. Rewards and journal changes after the message
are applied only when the event resumes, then use the existing save fields.

Complete version-1 saves remain readable. They did not record these fields,
so their histories start empty. Earlier quest resolutions cannot safely be
reconstructed from active bits: an absent bit could mean either finished or
never accepted. Consequently, the quest count after loading such a save covers
only resolutions recorded from then onward. No historical completion is
invented.

The save reader rejects malformed numeric cells, non-finite coordinates,
missing required world or character records and invalid collection counts.
Version 2 also requires its final `end` record, detecting interrupted writes.
Failed reads leave the caller's state unchanged and are shown as corrupt slots.

Saved active-map memory is restored as a snapshot. Loading a save from an
earlier day does not expire its defeated enemies against the session being
replaced. Ordinary map revisits still apply the map's refill interval, and
remembered door state overrides the map's initially-open defaults. These are
StarHaven persistence guarantees, covered by `tests/test_map_memory.cpp`.

Map memories use lowercase ASCII filenames, retaining the extension. Travel
and saves therefore share one snapshot across spellings such as `Out01.Odm`
and `out01.odm`. When an older save contains duplicate spellings, its last
stored snapshot wins; saving replaces that map's old memory with its live
state. The synthetic reward/travel/return/save/reload regression also checks
found gold, packed and waiting chest rewards, doors, and defeated enemies.
This verifies the engine's state lifecycle, not an uninterrupted MM6 campaign.

## Main quest check

`just campaign` builds and runs a single party from New Game through the
[main quest](../how-to/main-quest.md) using the installed data. It starts
with the ordinary letter and opening assignment. Each subsequent quest
item, topic change, seal and award must come from play commands. It checks
that the exit cannot grant victory before the Queen falls, that the Ritual
is consumed on success and that the Hive stays sealed after reloading.

The local run reached the ending after 103 event calls. Leaving the Hive
and trying the sealed entrance brought the totals to 105 calls and 80 map
transfers. Three in-memory save round trips restored the party and map
memories. The journal measured 17/52 quests, 11/58 awards and 0/93 notes
(13%). Award 35 is outside the script-granted manifest.

The check selects a nearby point on terrain or a floor and uses the game's
aiming rules for placed interactions. It checks opening hours, current
speakers and topics, takes chest rewards and makes weapon attacks. It moves
between those points directly and omits trap damage, combat timing and
enemy turns. It cannot certify walking paths, fight balance or all optional
quests. The separate [startup check](../how-to/play.md#verify-the-journey)
exercises SDL input and on-disk saves.

### Extended and walking checks

`just campaign --side` adds the candelabra and Goblinwatch hand-ins and
the fifteen obelisks before the main quest. It opens the cabinet before
taking the code and the hatch before the sewer transfer. Reloads check
quest history, items, awards and fragments. The same party finishes with
19/52 quests, 13/58 awards and 15/93 notes (23%) over 136 events, 112
transfers and six save round trips. A separate synthetic test fills all
203 entries and checks the audit after serialization. That test makes no
claim about reaching all entries in play.

`just campaign --opening` starts with the preset party, equips its starting
gear, fights a goblin and travels to D07 for the key. It uses the D18
switches and lift to reach the quest chest, returns for the first council
award and pays for training. A trap can incapacitate everyone. The run
then spends the normal week of recovery, returns to town and consumes
food to rest. A successful run can include these defeats.

`just campaign --walk` continues that party toward later assignments.
The planner searches eight movement directions and replays forward input
at 60 ticks per second. It turns the camera, checks actual targeting and
waits for moving doors. Attacks spend turns and recovery time. Both modes
still issue dialogue and travel commands directly. Neither drives the SDL
interface. A failed search or defeat in combat stops the run and reports
the map. The full walking route remains unverified.

On 2026-12-30 the opening check passed after 36 events and 8,340
movement ticks. The goblin fight took 15 rounds. Both trapped chests
led to recovery in New Sorpigal with the quest items intact. The longer
run reached the Devil Outpost at level 10 with starting gear and trained
weapon skills. The party fell after 11 rounds against monster 30, which
had 528 of 540 HP remaining. This result measures that party and strategy.

### Progression rules

- The engine records each distinct open stable visited after accepting the
  survey. Visiting all nine sets bit 117. The acceptance and turn-in scripts
  name the gates. The visit rule is `inferred`.
- After council clearance, Enter at the council invokes the transfer in
  Free Haven event 153. The event exists without a clickable surface.
  The counter shortcut and five-day overland travel are StarHaven choices.
- The [library audience](../formats/text-tables.md#the-kings-library-carries-the-archibald-machinery)
  depends on the bell. The [Queen's defeat](../formats/party-record.md)
  sets bit 202. Hive event 60 checks that bit and the Ritual, then sets bit
  237 and grants award 36. Both ending markers survive saving.
- Local variables 105–204 travel with their map. On departure, the engine
  stores them under map-specific keys above the script range. Returning to
  an expired map discards its parked values. Earlier saves retain the active
  values they recorded. The engine cannot reconstruct older maps' lost
  switches.

## Checking the manifest against an installation

The census with `--check` compares the actual IDs in each category.
A journal row needs text and a script that clears the quest or sets
the award or note. Of 94 note IDs set by scripts, note 10 has no text,
leaving 93 entries. Missing or extra IDs fail the comparison. Unreadable
tables or scripts fail the census.

## Reproduction

With the user's own installation configured:

```bash
export STARHAVEN_GAME_DIR=/path/to/MM6
just campaign
just campaign --side
just campaign --opening
./buildDir/completion_census "$STARHAVEN_GAME_DIR/data" --check
./buildDir/evt_info --arc
meson test -C buildDir completion script_walk save save_repository --print-errorlogs
```

The unit tests use synthetic scripts to cover assignment, resolution, repeated
rewards, namespace isolation and save/reload. The install-backed arc checks the
opening bit transition against the shipped script.
