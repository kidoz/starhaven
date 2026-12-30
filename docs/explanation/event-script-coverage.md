---
title: Event-script coverage audit
summary: Reproducible coverage of every shipped MM6 event script against the current walker, with missing-handler locations and a prioritized backlog.
doc_type: explanation
status: partial
last_updated: 2026-12-30
source_files:
  - src/game/script_object_effects.cpp
  - tools/evt_info.cpp
  - src/game/script_coverage.cpp
  - src/game/script_walk.hpp
  - tests/test_script_coverage.cpp
  - src/game/script_loot.cpp
  - tests/test_script_loot.cpp
  - src/game/script_objects.cpp
  - tests/test_script_objects.cpp
  - src/game/temporary_objects.cpp
  - tests/test_temporary_objects.cpp
tags:
  - events
  - compatibility
  - coverage
  - evidence
---
# Event-script coverage audit

The current walker dispatches **36 executable opcode values and one metadata
value**. The installation census on 2026-12-30 found **zero missing original
handlers**. Of 15,504 records, 12,897 dispatch, 2,192 supply metadata and 415
take the original default path. The strict check still fails on those 415
and on 398 records below the argument guards.

Opcode 34 has partial runtime support. Persistent ID-1 loot and temporary
IDs 1000/1050/2081/2100/4070/8080 have bounded live paths. Actor responses
and presentation gaps remain. Other IDs report explicit errors.

This is a static census of every `.EVT` in `icons.lod`, including global,
unused and template-like scripts. It does not prove event reachability, full
argument semantics, outcome application by the UI, or campaign completion.
Opcode 13 is integrated; its
[decoration semantics](../formats/map-events.md#opcode-13-changes-a-placed-decoration)
supersede the audit's tentative variable-operation label. Opcode 33 now
[displays a modal and resumes the event](../formats/map-events.md#opcode-33-displays-a-message-and-suspends-the-event)
after dismissal; all 88 records are covered. Opcode 41 now
[generates item rewards](../formats/map-events.md#opcode-41-generates-an-item-reward);
all 80 complete records generate valid items, with six short records reported.
Opcode 42 now [changes the current decoration's event](../formats/map-events.md#opcode-42-changes-the-current-decorations-event);
41 complete records pass, with six short records reported.
Opcode 23 now [changes indoor face attributes](../formats/map-events.md#opcode-23-changes-indoor-face-attributes):
32 complete records pass, with 13 short records reported. Collision and texture
animation respond to the flags. The alternate draw-path effect of mask `0x10`
remains a rendering gap; storing that bit does not certify its appearance.
Opcode 34 is now [decoded as object spawning](../formats/map-events.md#opcode-34-spawns-sprite-objects),
correcting its tentative party-coordinate label. Its
[persistent loot](../formats/map-events.md#persistent-event-loot) now survives
pickup, map memory and save/load. Temporary IDs 1000/1050/2081/2100/4070/8080 now move, collide
with indoor/model geometry and outdoor terrain, animate and expire in the live
adapter. ID 1050 transitions to 1051 on actor, party or decoration contact without damage.
IDs 1000, 1050/1051, 2081, 2100/2101 and 8080/8081 emit colored points; 1050 and 2100
also burst on replacement. ID 8080 skips emission on accepted contact, then
8081 emits stationary points; its other removal paths add no particles.
ID 8080 has its resisted actor response and 8081 replacement, and removes
immediately on party or decoration contact. ID 4070 transitions to 4071 on actor or
party contact. IDs 1000, 2081 and 2100 deflect from actors with a resource-timed hurt
animation; IDs 1000/2081 also slow on party contact while keeping their original
expiry, and ID 2100 transitions to 2101 on party or decoration contact.
IDs 1000/2081 now redirect from blocking decorations while preserving their clocks and trails.
ID 4070 also deflects from decorations, keeping its timed replacement and distance cutoff. Remaining work
includes other object IDs and trails, exact character-contact/AI
parity, terrain material responses, sound and other original object behavior.

## Reproduce

```bash
just build
export STARHAVEN_GAME_DIR=/path/to/MM6
./buildDir/evt_info --coverage > /tmp/event-coverage.tsv
./buildDir/evt_info --coverage --strict > /tmp/event-coverage-strict.tsv
```

The normal audit exits 0 when every script was read and parsed, even with
known coverage gaps. `--strict` returns 1 if any unsupported or short-argument
record remains; it currently fails by design. Missing resources, failed
payloads, malformed containers/records, duplicate case-insensitive script
names, or an archive with no `.EVT` entries also return 1. Invalid coverage
options return 2. Failed script names remain in the report; partial counts
must never be presented as a complete census.

The deterministic TSV contains schema comments and four row types:

| Row | Contents |
| --- | --- |
| `SUMMARY` | Completion flag, scripts seen/parsed, scoped event count and record totals |
| `OPCODE` | Numeric opcode, current dispatch classification, original handler/default path, distinct script/event counts, record totals and argument-size histogram |
| `SCRIPT` | Filename, parse status, unique event count and record totals |
| `LOCATION` | Every unsupported or short-argument record: filename, event, sequence, zero-based record index, opcode, argument size and event features |

Counts columns are `records`, `dispatched`, `metadata`, `unsupported`,
`short_arguments`, `original_handler_gaps`. Dispatched, metadata and unsupported
sum to `records`; the last two columns are subsets of dispatched and unsupported,
respectively. A repeated opcode in one event adds multiple records but only
one distinct event. Equal event IDs in different scripts remain distinct.
All branches and records after terminators are counted, without executing them.

Filenames escape backslash, tab and line endings. Output contains no argument
bytes, dialogue, quest text or string-table contents. An exhaustive synthetic
test probes the real walker with all 256 byte opcodes to detect classification
drift. Minimum argument sizes reflect current length guards, not a complete
format validator; checks on values, strings and variable types remain outside
this measure.

## Historical baseline from September 2026

Audited 2026-09-17 with partial opcode-34 loot support on engine base `f28413c`.
The original audit at `b6a5cc7` had 609 missing-handler records; opcode 13
removed 110, opcode 33 removed 88, opcode 41 removed 86 and opcode 42 removed
47; opcode 23 removed 45. Adding opcode-34 dispatch moves another 55 records
out of that static category, leaving 178, despite incomplete object semantics.
Source: user-owned
MM6 GOG installation, `data/icons.lod`,
32,772,165 bytes, SHA-256
`2e8f2c0d0b88776eb2b09c5ad1a6937b5e4aff88c2190d3340327eb5b813bd18`.
Build: Apple Clang 21 on ARM64 macOS, Meson 1.12.0. Original files remained
read-only. No claim is made for other editions without a separate census.

All figures below are `observed` from `evt_info --coverage`:

| Measure | Count |
| --- | ---: |
| Scripts enumerated and parsed | 83 / 83 |
| Parse or payload failures | 0 |
| Distinct `(script, event)` pairs | 3,332 |
| Total records | 15,504 |
| Records whose opcode has a walker handler | 12,719 |
| Metadata records (opcode 4) | 2,192 |
| Unsupported records | 593 |
| Unsupported records with an original handler | 178 |
| Unsupported records on the original default path | 415 |
| Dispatched records below the current argument-length guard | 311 |
| Distinct opcode values | 90 |
| Executable / metadata / unsupported opcode values | 29 / 1 / 60 |

The [original dispatch table](../formats/map-events.md#the-complete-opcode-table)
bounds execution to 1–43, with six default-path cases inside that range.
Of the 60 values unsupported in September, 53 followed the original default path.
The other seven received handlers in November. This distinction reuses the recorded executable
research; the audit does not newly establish original opcode semantics.
An explicit runtime policy for those default-path records remains follow-up
work; the audit preserves them in the raw unsupported count.

Recounted 2026-11-22 after opcodes 3, 8, 10, 12, 22, 24, and 43 were
dispatched, with the same `icons.lod` digest: 12,897 dispatched records,
2,192 metadata, 415 unsupported, 398 below the current argument guard, and
0 original-handler gaps. The 415 unsupported records are the original
default path. `observed` by `evt_info --coverage`.

Feature co-occurrences in the TSV identify candidate quest, door and travel
risks. They do not prove the missing instruction executes on the same branch
or blocks the feature. Opcode-34 resource errors are outside this static
missing-handler classification and must also be considered during playtesting.

## Formerly missing handlers

Opcodes 3, 8, 10, 12, 22, 24, and 43 now have walker cases. The census below
is the 2026-09-17 classification, kept so the old frequencies stay attached
to their examples. A current `evt_info --coverage` run moves a well-formed
record of these opcodes from unsupported to dispatched, and a short record
into the argument-guard column. Semantics are in
[`map-events.md`](../formats/map-events.md#the-complete-opcode-table).

| Opcode | Reading | Records | Scripts | Events | Example |
| ---: | --- | ---: | ---: | ---: | --- |
| 8 | Character reaction by category (`observed`) | 60 | 20 | 36 | `D17.EVT / 29 / 7` |
| 22 | Reset dialogue and speak to an NPC (`observed`) | 28 | 21 | 22 | `D04.EVT / 52 / 2` |
| 12 | Set a picture name (`observed`) | 25 | 13 | 19 | `OUTE3.EVT / 231 / 5` |
| 3 | Play a `DSOUNDS` id (`observed`) | 24 | 12 | 18 | `D17.EVT / 29 / 3` |
| 24 | Set or clear a group flag (`observed`) | 19 | 9 | 10 | `OUTD3.EVT / 220 / 2` |
| 10 | Set the in-world gate (`observed`) | 15 | 9 | 9 | `OUTC1.EVT / 211 / 2` |
| 43 | Check a skill byte and jump (`observed`) | 7 | 7 | 7 | `T7.EVT / 1 / 1` |

## Prioritized next work

Priority is `inferred` from frequency, event co-occurrence and the existing
handler research. Trace each selected operation's inputs and state effects
before implementing it, then add a synthetic walking test and an install-backed
behavior check. A handler that merely consumes a record is not completion.

1. **Object lifecycle remains the open half of opcode 34.**
   Opcode 34 creates sprite objects, including persistent loot and temporary
   effects. Its 30 complete D18 records require motion, collision, expiration
   and impacts. IDs 1000/1050 now run in live simulation and rendering, with an
   event-56 branch probe; CD2's ID-2081 effect and ID-1 loot pass a combined
   entry-path probe, including pickup and save/map return.
   IDs 1000, 1050/1051, 2081, 2100/2101 and 8080/8081 now have colored point trails,
   including the 1050/2100 impact bursts and the 8080 no-burst transition.
   Decoration responses now cover all six supported temporary families.
   A 2026-11-22 census of all 45 complete opcode-34 records finds only IDs 1,
   1000, 1050, 2081, 2100, 4070, and 8080, plus ID 36. ID 36 has no descriptor
   and stays a spawn error. The ten short records carry no object id.
   Remaining sound paths and other trails are still open. IDs 1050 and
   2100 now request sound ID 1 through the original zero-spell lookup on
   replacement; its absence makes shipped impacts silent. ID 2100 actor
   deflection bypasses the sound request. Keep
   the absent descriptor ID 36 in ZNWC visible. Opcode 23 already changes passage collision.
   Opcode 43 now checks the acting member's skill byte and jumps. Opcode 10's
   gate lets Left and Right shove the weather drift while it is clear.
2. **World and interaction effects 12, 22, 3, 8, and 24 are dispatched.**
   Opcode 3 plays a resolved `DSOUNDS` id. Opcode 8 binds a quick spell when
   the current binding allows it. Opcode 12 repaints outdoor model facet 42
   when that model exists. Opcode 22 resets the
   dialogue choices and opens a seated NPC. Opcode 24 updates the group mask.
3. **Default-path records stay on the original skip path.** The 415
   unsupported records are opcodes the executable does not dispatch. The 398
   short records were checked for reachability on 2026-11-22 and are not
   loaded. Do not invent handlers for either set.

The operand audit, live ID-1000/1050/2081/2100/4070/8080 effects and persistent ID-1 loot are
implemented. Temporary effects clear on successful map open/load; original
persistence parity and the remaining IDs are still open. FC-2's audit exists;
opcode completeness remains open.

## Short records and limits of the census

All 398 below-guard records are in ten scripts (`observed`, recount
2026-11-22 from `evt_info --coverage`):

| Scripts | Short records | Events |
| --- | ---: | ---: |
| `DBM1.EVT` through `DBM5.EVT` | 59 each (295 total) | 36 each |
| `DDB1.EVT` | 47 | 26 |
| `OUT.EVT` | 34 | 34 |
| `LWSPIRAL.EVT` | 13 | 13 |
| `DWJ1.EVT` | 5 | 5 |
| `SPIRAL.EVT` | 4 | 4 |

None of these ten stems is a `.blv` or `.odm` in `Games.lod` (67 map files).
No opcode-6 destination names any of them. Map load reads only
`<map stem>.EVT`, and the global bank is `GLOBAL.EVT`, so none of the 398
records is loaded. `observed`

Every four-byte opcode-26 record is in that set: thirteen in `LWSPIRAL.EVT`
and four in `SPIRAL.EVT`. Their layout can stay below the 13-byte Ask guard.
They are not a player path.

The repetitive zero-byte and one-byte rows in the DBM/OUT scripts read as
authoring templates (`inferred`). They stay in the totals. The 415
default-path records remain the executable's skip path and are separate from
this reachability result.

Coverage also does not establish correct event entry points, timer firing,
branch targets, character selection, typed-variable behavior, persistence of
every outcome, or service/UI integration. These remain behavioral acceptance
work, alongside the [campaign completion contract](campaign-completion.md).

## Validation

Coverage tests exercise
all 256 opcode classifications against the actual walker, repeated records and
scoped events, mixed-case extensions, deterministic output, argument guards,
bad containers/records/payloads, duplicate names, no-script input, and TSV
escaping without raw argument output. The local census reads the original
installation without executing events or writing saves. The separate
`evt_info --messages` mode probes all 88 message records and verifies three
full-event pause/resume flows in disposable walker state. The 34-beat arc
regression now explicitly acknowledges the obelisk message before expecting
its journal fragment.

`evt_info --generated-items` loads the user-owned item-generation tables and
checks every opcode-41 request with a fixed seed: 86 records, six short,
80 generated, ten explicit ID overrides, zero failures. Its additional
GLOBAL 426 flow verifies reward generation, subsequent variable mutation and
opcode 42 changing the next event to 424. A second walk of 424 gives no further
item reward. Synthetic tests
cover generated metadata, subsequent item checks/takes, modal continuation,
full packs, save/reload random continuity, and malformed save rejection.

`evt_info --decoration-events` verifies all 47 setter records (six short,
17 hide operations, 24 event changes) and loads all 67 raw map files, including
unused maps. All 788 active implicit decoration interactions resolve to GLOBAL
under the engine's deterministic initialization. This checks joins, not every
branch of every global event. The normal map smoke uses the 55 non-placeholder
catalogue maps. Synthetic tests cover initialization thresholds, the 124-slot
limit, explicit local events, targeting and wall occlusion, per-placement state,
modal context, visibility ordering, byte wrapping and version-5 save validation.

## Indoor face verification

`evt_info --face-bits` validates all 32 complete opcode-23 records against
four loaded maps. It reports the 13 short records separately and preserves
all 45 in the denominator. It also walks CD2 event 33 from sequence 5 to
open the passage, D12 event 22 followed by 23 to start/stop a painting,
and D17 event 55 to start another painting. All three flows include a
version-6 save/reload check; no saves are written to the user's slots.
The 15 uses of mask `0x10` verify stored attributes only, with the rendering
difference explicitly unresolved. These are effect probes, not proof of every
branch's reachability in a player campaign.

## Object-spawn verification

`evt_info --object-spawns` decodes every opcode-34 request and checks its
DOBJLIST/DSFT/ITEMS joins without executing it. The 2026-09-11 audit on engine
base `f743726` finds 55 records in 11 scripts and 22 events: ten short,
44 fully resolved and one missing descriptor (`ZNWC / 65 / 1`, object ID 36).
Complete requests specify 165 objects, of which five belong to the unresolved
record. All 44 matched descriptors select sprite group heads, including frame
zero. The tool returns 1 for the missing descriptor and explicitly labels runtime
support as partial IDs 1/1000/1050/2081/2100/4070/8080. This expected audit failure is an installation finding,
not a failed hermetic test or evidence of a supported opcode.

Synthetic tests cover all 22 truncation boundaries, signed extremes, zero and
maximum counts, nonzero scatter flags, trailing bytes, distinct descriptor and
item ID spaces, first-match semantics, compiled-byte narrowing, missing tables,
and descriptor indices at and beyond the 16-bit limit. The new 22-byte dispatch
guard moves ten short opcode-34 records into the 311 below-guard records.

`evt_info --object-loot [PPM]` passes CD2 events 35/36 from entry with the default
counter: ID-2081 motion, drawable animation, colored particle trails and
expiration without impact. Particles outlive the effect, then expire separately;
pause, clear and contact paths have synthetic coverage. The probe also checks
unchanged gameplay RNG. These checks are followed by persistent-loot full-pack
handling, memory, save/reload and pickup exactly once. Repeat activation and the alternate counter branch are checked.
No user saves are written. These are installed engine paths, not proof of
natural player reachability or original-runtime visual parity. Synthetic
regressions add wall occlusion, modal continuation, refill and malformed saves.

`evt_info --object-1000-reaction` seeds all ten D18 ID-1000 requests and checks
actor deflection, timed hurt animation, unchanged health/buffs/RNG, later
floor bounces and expiry at the original 768-tick deadline without detonation.
The effect retains its zero-scale null billboard and now has a separate colored
point trail. A settled ID 1000 skips actor, party and decoration searches, matching
the original grounded early return. These are controlled branch/application
checks, not natural event reachability or original collision parity. The separate
`--object-1000-party` probe runs the same ten requests against the party body:
initial and later re-entry contacts slow the effects without actor response,
damage or replacement. Gravity, bouncing, animation age and tick-768 expiry
remain intact; post-launch RNG stays unchanged. The `--object-1000-trail [PPM]`
probe separately checks visible descriptor-colored points and their eventual
expiry for all ten requests. Trails use a bounded pool, fixed visual cadence
and independent RNG; pause and map clear apply to the surviving particles too.
`--object-1000-decorations` checks all ten requests against a blocking D18
resource with controlled placement and hidden-placement controls. It verifies
damping, later floor bounces, ordinary trails, unchanged RNG and the original
768-tick deadline through final particle expiry. The live adapter follows
opcode-13 visibility and descriptor changes. Remaining decoration families
and original-runtime collision/visual parity remain follow-up work.

`evt_info --object-1050-trail [PPM]` checks all twenty D18 ID-1050 requests
through flight, controlled party impact, the stationary replacement and final
particle expiry. An impact bursts using the incoming descriptor color; later
1051 points use the replacement descriptor. The `--object-1050-decorations`
probe checks the same twenty records against a blocking D18 decoration with
hidden-placement controls: forty replacements, incoming-color bursts, stationary
trails and separate particle expiry. Decoration impact uses the same transition
without radial deflection or decoration-event activation; both live adapters
follow current opcode-13 visibility and descriptor changes. Geometry, actor and timed-expiry
routes, differing colors, flag gating, far removal and cadence-aligned
transitions also have synthetic coverage. The shared fixed visual cadence and
independent RNG remain engine policies, without original visual parity claims.

`evt_info --object-2081-reaction` additionally checks both CD2 effect requests
against controlled actors: deflection with no replacement or damage, unchanged
animation age and 48-tick expiry, and an 80-tick resource-defined hurt animation
that outlives the effect. Health, buffs and object RNG are preserved. This
shares ID 2100's ordinary actor response but bypasses its impact-handler
cutoff. The `--object-2081-party` probe covers the distinct party response for
both CD2 requests: slowing without deflection or actor reaction, continued
animation and the original expiry. It compares against no-party motion and
preserves object RNG. Party/actor overlap latches and contact ordering are
engine policies tested with synthetic fixtures. The `--object-2081-decorations`
probe compares both requests against blocking and hidden decoration placement.
It checks damping, constant no-gravity motion, retained animation age, eleven
trail points per effect, the tick-48 deadline and final particle expiry.
Current descriptor/visibility changes, settled effects and contact ordering have
synthetic coverage. Original collision and full AI-state parity remain open; see the
[temporary-object specification](../formats/map-events.md#temporary-object-lifecycle).

`evt_info --object-impact [PPM]` passes D01 event 47's object requests: three
ID-2100 objects follow gravity and loaded geometry, become stationary ID-2101
animations, then expire. It checks the event's one-time counter and drawable
replacement frames; all three finish by tick 253 in the inspected installation.
Flight points, the incoming-color impact burst, stationary replacement trails
and final particle expiry are also checked, with unchanged gameplay RNG. The
optional PPM contains the point scene. Synthetic tests cover distinct colors,
flags, custom deadlines, far removal, pause, clear and batched updates.
Actor contacts and the event's companion chest/summon outcomes are outside this
probe. See the [temporary-object specification](../formats/map-events.md#temporary-object-lifecycle)
for the actor-contact exception and remaining presentation/persistence gaps.
The separate `--object-reaction` probe verifies that exception with controlled
actor placement: three contacts/deflections, continued ordinary trails without
an immediate replacement or burst, 80 valid
hurt-animation samples on a reset simulation clock, and later floor impact and
expiry. It preserves actor health, an active buff and the object RNG. This is
not natural encounter reachability or full original AI-state parity.
The `--object-party` probe exercises the distinct party path: three immediate
2101 transitions and removals, with 144 drawable stationary samples over its
48-tick resource lifetime. It also verifies the immediate particle burst and
subsequent stationary emission. It uses controlled party overlap, excludes map
geometry and companion outcomes, and preserves the object RNG.

The `--object-2100-decorations` probe verifies D01 event 47's three objects
against a blocking D01 decoration descriptor with controlled placement and
hidden-placement controls. It checks one replacement/burst per object, stationary
trails, tick-48 expiry and independent particle expiry. Both live adapters follow
opcode-13 changes. Synthetic tests cover actor deflection followed by decoration
impact in the same tick, collision ordering, flag gating and the distance cutoff.
This preserves the distinct actor exception; original collision/visual parity
and natural encounter placement remain unverified.

`evt_info --object-expiry` seeds OUTE3 event 220 at sequence 4: 45 ID-4070
objects change into ID 4071 at tick 256 and disappear at tick 336, with 3,600
drawable replacement samples. Geometry contacts preserve ID 4070, as verified
by synthetic floor/ceiling tests. The probe skips opcode 3 and the preceding
ID-1050 requests. The terrain-enabled probe records 110 terrain contacts and
15,075 changed position samples against a model-only control. The separate
`--object-contacts` probe now verifies controlled actor and party overlap for
these requests: 45 transitions for each target category, 90 removals and 7,200
valid replacement sprite samples, without target damage or resistance draws.
Terrain materials, natural activation and exact original selection remain gaps;
these probes are bounded object-behavior evidence, not full event acceptance.

`evt_info --object-removal` exercises OUTD3 event 200 after its unsupported timer
record, with activation counter 105 seeded. Its three ID-8080 requests animate,
trail and remove on geometry contact or expiry without a detonation or
replacement. The capped/disabled branches are checked; an empty-geometry
control verifies the full 768-tick lifetime. Both runs check ordinary emission,
no particles on removal, unchanged RNG and final particle expiry. Controlled
party overlap after 11 flight ticks removes all three requests without new
particles or resistance draws; no-party controls remain active and emit.
Natural party placement, companion summons and actor contacts are excluded.
The separate `--object-actor [PPM]` probe checks accepted, resisted and immune
contacts after the same flight warmup. None emits on contact. Acceptance checks
all 96 ticks of stationary 8081 animation, 23 replacement-colored points and
visible rendering; all three cases retain flight points until their expiry.
The optional PPM captures the point renderer. This does not prove natural
activation or original collision/visual parity; see the
[temporary-object specification](../formats/map-events.md#temporary-object-lifecycle).

`evt_info --object-2100-sound` checks D01's three objects against controlled
actors, a later floor, party and decorations. Actor deflections request no
impact sound; each later 2101 transition requests absent sound ID 1 once.
The probe preserves replacement deadlines, particles and gameplay RNG, while
synthetic cases also check same-tick actor/party and actor/decoration ordering.
Original audible mixing and natural encounter placement remain unverified.

`evt_info --object-1050-sound` checks ID 1050's sound requests alongside the
D18 decoration-impact and particle lifecycle. Each transition requests ID 1;
the installed table has no matching row, so it remains silent without a
Fireball-spell fallback. Synthetic cases cover all transition causes, batching,
flag gating and both adapters. Original audible mixing remains unverified.

`evt_info --object-8080-decorations` checks the three OUTD3 requests against a
blocking decoration with controlled placement and hidden controls. Two flight
points per object survive immediate removal on tick 12, which adds no particle,
replacement or area notification. Controls remain alive and emit normally;
retained particles later expire without changing gameplay RNG. Synthetic cases
cover absent/invalid 8081 resources, zero speed, distant contacts, current
opcode-13 changes and competing accepted/resisted actor hits. Decoration hits
use no actor callback. Original collision/visual parity and natural placement
remain unverified.

`evt_info --object-4070-decorations` verifies all 45 OUTE3 event-220 objects
against a blocking descriptor with controlled placement and hidden controls.
Decoration contact deflects and damps without immediate replacement or particles;
timed expiry still produces 45 ID-4071 effects at tick 256, with 3,600 stationary
samples before removal at tick 336. Gameplay RNG is unchanged. Both live
adapters follow opcode-13 changes; synthetic cases also cover continued movement,
contact ordering, overlap separation, distance cutoff and settled-object search
suppression. Natural event activation, terrain materials and original collision
rounding/visual parity remain outside this acceptance.

`evt_info --object-1050-contacts` seeds D18 event 56's four ID-1050 spawn
branches and checks controlled character contact. Eight actor and eight party
contacts create stationary 1051 effects, with 768 valid samples over their
48-tick lifetime before all 16 replacements expire. Health, an active actor
buff and the object RNG stay unchanged. Geometry, the event-entry timer and
natural reachability are outside this probe.

### Temporary-object simulation probe

Run `STARHAVEN_GAME_DIR=/path/to/MM6 ./buildDir/evt_info --object-lifecycle`.
The 2026-09-18 probe seeds D18 event 56's six spawn branches through the
walker and the same `ScriptObjectEffects` application helper used by the live
adapter. It simulates against the loaded map's collision polygons and resolves
the selected animation frames with a fixed explicit seed. ID 1000 selects the
zero-scale null frame and has no billboard; its separate trail is checked by
`--object-1000-trail`. The lifecycle probe counts null samples separately and
requires drawable 1050/1051 sprites.
It creates all 12 requested objects, records eight 1050→1051 transitions and
16 bounces, and removes all 12 by tick 768. It fails on missing resources,
rejected requests, pool drops, unfinished objects or absent movement/impact
coverage. Output is numeric metadata; it does not write saves.

Synthetic tests additionally cover signed/zero speed, frame zero, scatter draw
consumption under capacity exhaustion, resource failure atomicity, pause,
expiry and replacement lifetime, floor bounce and rest, deep initial overlap,
large-step collision, and the far-impact cutoff. The collision helper covers
faces, edges, vertices, floors, walls and ceilings.

This is a seeded branch/application/resource witness, not an original-runtime
comparison or natural player-reachability proof. Synthetic regressions also
cover the shared loot/effect capacity, fractional ticks, paused animation, impact
animation reset and map-boundary clearing. Original collision arithmetic, exact
character-contact parity, visual parity, sound, other trails and temporary
persistence remain open. See the
[temporary-object specification](../formats/map-events.md#temporary-object-lifecycle).
