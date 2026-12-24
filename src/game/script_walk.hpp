#ifndef STARHAVEN_GAME_SCRIPT_WALK_HPP
#define STARHAVEN_GAME_SCRIPT_WALK_HPP

// Walking an event, step by step, the way using a door or a switch runs it.
//
// The machinery is the decoded conditional set: a check jumps to a step of
// its own event when it passes, give/take/set move a typed variable, goto
// jumps unconditionally, and end stops. Quest bits, items and gold are the
// three types whose meaning is established; every other type is a numbered
// variable this walker holds. What a check passing means — at least, rather
// than exactly — is `inferred`; both shipped flows read naturally either
// way. See docs/formats/map-events.md.

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/world/map_script.hpp"
#include "game/script_items.hpp"

namespace starhaven::game {

// How many steps one use may execute before the walker calls it a loop.
inline constexpr int kWalkBudget = 256;

// What the party brings to a walk. Bits and variables persist between walks;
// items and gold are the caller's view of the packs and the purse, refreshed
// before each walk and read back after.
struct WalkState {
    std::set<int> bits;
    // Quest resolutions are history, separate from the active journal bits.
    // A reached quest-bit Take records the script's resolution, even when
    // the party brought the objective before accepting the assignment.
    std::set<int> resolved_quests;
    std::map<int, int> variables;
    std::vector<int> items;
    int gold = 0;

    // Events disabled by opcode 32 (the riddle gates and the Oracle's matched
    // on/off pairs). An id absent from the set is on; an id present is off.
    // Persistent like the bits, so a switch thrown in one walk stays thrown.
    std::map<std::string, std::set<int>> disabled_events;

    // The other party-level currencies the prose join named: experience and
    // food rations, moved by give and take the way gold is.
    int experience = 0;
    int food = 0;

    // The six clocks that exist only for scripts — ids 216..221. The
    // executable stamps them with the world clock; the walk has none, so it
    // keeps whatever the script set.
    std::array<int, world::kScriptTimerCount> timers{};

    // The 512 bits every character carries at `+0x1530`. Like the six clocks,
    // nothing but a script ever touches them — the walk keeps them party-wide
    // because it models the party and not the member a property names, as it
    // does for every other per-character property.
    std::set<int> character_bits;

    // The honors earned: `Awards.txt` rows, set by quest events and worn on
    // the sheet. Persistent like the bits.
    std::set<int> awards;
    std::set<int> autonotes;  // Autonotes.txt rows the chronicle holds

    // The quest chain's NPC rewrites, persistent like the bits: topic slots
    // overridden per (npc, slot) — zero clears — and where an NPC has been
    // moved, zero meaning away.
    std::map<std::pair<int, int>, int> npc_topics;
    std::map<int, int> npc_places;

    // The acting member's thirty-one packed skill bytes, and which member
    // that is. Opcode 43 reads the points in the low six bits. Opcode 8's
    // category 4 uses the member. Callers that have no party leave both zero.
    std::array<int, 31> skills{};
    int actor = 0;
    // Each member's bound quick spell, the word at character +0x157c.
    // Zero means unbound. Opcode 8 reads the current value before replacing it.
    std::array<int, 4> quick_spells{};

    // Opcode 10's in-world gate. Nonzero is what the original stores when
    // the second argument byte is nonzero.
    bool world_gate = false;

    // Opcode 12 picture names, keyed by group and slot.
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::string> pictures;

    // Opcode 24 masks. A negative slot updates the group; a specific slot
    // keeps its own mask.
    std::map<std::uint32_t, std::uint32_t> group_flags;
    std::map<std::pair<std::uint32_t, std::int32_t>, std::uint32_t> slot_flags;

    // What the random-jump opcode rolls with: a small xorshift state the
    // walker advances on each roll, so a test can pin the dice.
    std::uint32_t luck = 0x9E3779B9u;
};

// Transient text selection carried across a modal continuation, never saved.
struct WalkPresentation {
    int message = -1;
};

// What one use of one event did.
struct WalkOutcome {
    bool ran = false;  // the map defines the event
    // Sequence and opcode, without game text; callers report these gaps.
    std::vector<std::pair<std::uint8_t, std::uint8_t>> unsupported;
    std::vector<int> said;  // message string indices, in walk order
    // A location title (opcode 5) and the interactable noun (opcode 35):
    // each a string index like `said`, but singled out because they head the
    // dialogue rather than running through it. At most one of each per event.
    int title = -1;
    int name = -1;
    std::vector<data::GeneratedItem> generated_items;
    std::vector<ScriptItemChange> item_changes;    // grants and takes in execution order
    std::vector<std::uint8_t> failed_decorations;  // opcode 42 without a current decoration
    std::vector<std::uint8_t> failed_items;        // generation service/data errors, by sequence
    std::vector<int> given;                        // item ids that entered the packs
    std::vector<int> taken;                        // item ids that left them
    std::uint32_t building = 0;                    // a counter to open, or 0
    int chest = -1;                                // a chest to open, or -1
    std::optional<world::MapTravel> travel;

    // Faces to re-texture: a thrown switch is drawn thrown.
    std::vector<std::pair<std::uint32_t, std::string>> retextures;
    std::vector<world::FaceChange> faces;  // attribute changes and repaints, in execution order
    std::vector<world::DecorationChange> decorations;

    // Doors to move: the id opcode 15 throws, and its state byte — 0 shuts,
    // 1 opens, and the rare 2 reads as a toggle. `inferred`
    std::vector<std::pair<int, int>> doors;

    // Monsters to summon: the map's encounter slot, the A/B/C variant, how
    // many, and where, in MM6's own coordinates.
    struct Summon {
        int slot = 0, variant = 0, count = 0;
        int x = 0, y = 0, z = 0;
    };
    std::vector<Summon> summons;

    // Sprites to launch, in MM6's own coordinates. What flies is the
    // record's; how fast, and that an aimless one flies at the party, are
    // the session's.
    std::vector<world::MapLaunch> launches;
    struct ObjectSpawn {
        std::uint8_t sequence = 0;
        world::ObjectSpawnRequest request;
    };
    std::vector<ObjectSpawn> object_spawns;

    // Opcode 3 sounds, opcode 8 quick-spell bindings, opcode 12 pictures, and
    // opcode 24 flag updates, in execution order. Sound id 0 plays nothing.
    std::vector<world::ScriptSound> sounds;
    struct QuickSpell {
        int member = 0;
        int spell = 0;
    };
    std::vector<QuickSpell> quick_spells;
    std::vector<world::ScriptPicture> pictures;
    std::vector<world::ScriptGroupFlags> group_flags;
    std::optional<int> speak_npc;
    bool dialogue_reset = false;
    bool world_gate_changed = false;

    // A question the event stopped at: string indices for the prompt and
    // the two spellings of the accepted answer, the step a match jumps to,
    // and the one a miss falls through to. The caller collects the typing
    // and walks the event again from whichever step the answer earns.
    struct Ask {
        int prompt = 0;
        int answer_a = 0;
        int answer_b = 0;
        std::uint8_t step_on_match = 0;
        std::uint8_t step_on_miss = 0;
    };
    std::optional<Ask> ask;

    struct Message {
        int text = -1;      // last selected long text (or global NPC text)
        int resume_at = 0;  // 256 means no matching byte sequence, never wrap to zero
    };
    std::optional<Message> message;

    // The hurts an event deals: who (0..3 a member, 4 the user, 5 all,
    // 6 one at random), the element as a resistance index, and how much —
    // answered by that member's own resistance when the caller applies it.
    struct Harm {
        int target = 0;
        int element = 0;
        int amount = 0;
    };
    std::vector<Harm> harms;

    // Gold that was found rather than paid: type 22's sums, already added
    // to the purse, reported apart so a Factor's "bonus on all gold found"
    // can ride on exactly these.
    std::int64_t gold_found = 0;
    int experience_paid = 0;

    // A cure's healing, and the permanent gains a barrel or shrine gives:
    // the seven attributes in 32..38 order, the five resistances in 46..50
    // order. Who in the party receives them is the caller's choice.
    int healed_hp = 0;
    int healed_sp = 0;
    std::array<int, 7> stat_gains{};
    std::array<int, 5> resist_gains{};

    // Whether anything observable happened, which is what decides if the
    // strike that ran the event was consumed by it.
    [[nodiscard]] bool acted() const noexcept {
        return !said.empty() || title >= 0 || name >= 0 || !given.empty() || !taken.empty() ||
               building != 0 || chest >= 0 || travel.has_value() || !retextures.empty() ||
               !faces.empty() || !decorations.empty() || !failed_decorations.empty() ||
               !generated_items.empty() || !failed_items.empty() || !doors.empty() ||
               !summons.empty() || !launches.empty() || !object_spawns.empty() || !sounds.empty() ||
               !quick_spells.empty() || !pictures.empty() || !group_flags.empty() ||
               speak_npc.has_value() || dialogue_reset || world_gate_changed || ask.has_value() ||
               message.has_value() || !harms.empty() || gold_found != 0 || healed_hp != 0 ||
               healed_sp != 0 ||
               std::any_of(stat_gains.begin(), stat_gains.end(), [](int g) { return g != 0; }) ||
               std::any_of(resist_gains.begin(), resist_gains.end(), [](int g) { return g != 0; });
    }
};

// Stable namespace for event IDs, shared by execution and saved state.
[[nodiscard]] inline std::string script_scope(std::string_view name) {
    std::string scope{name};
    for (char& letter : scope) {
        letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
    }
    return scope;
}

// Run one event against the party's state. Undecoded opcodes are reported
// in the outcome while execution continues for compatibility.
// `resume_at` walks from a named sequence instead of the top — how an
// answered question continues at the step its answer earned.
[[nodiscard]] inline WalkOutcome
walk_event(const world::MapScript& script, std::uint16_t id, WalkState& state, int resume_at = -1,
           std::string_view script_name = {}, WalkPresentation* presentation = nullptr,
           ScriptItemGenerator* item_generator = nullptr,
           std::optional<std::uint32_t> decoration = std::nullopt) {
    WalkOutcome out;
    WalkPresentation transient;
    auto& text = presentation != nullptr ? *presentation : transient;
    const std::string scope = script_scope(script_name);
    if (const auto disabled = state.disabled_events.find(scope);
        disabled != state.disabled_events.end() && disabled->second.contains(id)) {
        return out;
    }
    const auto steps = script.event(id);
    if (steps.empty()) {
        return out;
    }
    out.ran = true;

    const auto value_of = [](const world::ScriptStep& step) {
        std::uint32_t value = 0;
        for (std::size_t i = 4; i >= 1; --i) {
            value = (value << 8) | step.arguments[i];
        }
        return static_cast<int>(value);
    };
    // A jump names a sequence number; the header shares sequence zero with
    // the first real step, so it is excluded from the search.
    const auto step_at = [&steps](std::uint8_t sequence) {
        for (std::size_t i = 0; i < steps.size(); ++i) {
            if (steps[i].sequence == sequence && steps[i].opcode != world::kOpcodeHeader) {
                return i;
            }
        }
        return steps.size();
    };
    // The same xorshift the random-jump opcode uses. Opcode 8's unspecified
    // category picks a member with it. The original draws from its own
    // generator; sharing this one keeps a test able to pin the choice.
    const auto roll_member = [&state] {
        state.luck ^= state.luck << 13;
        state.luck ^= state.luck >> 17;
        state.luck ^= state.luck << 5;
        return static_cast<int>(state.luck % 4);
    };
    // The quick-spell switch at 0x488ffc, indexed by the current spell minus 2.
    // Kind 2 always stores the new id. Kind 1 leaves the binding alone. Kind 0
    // stores it only for spell ids 34, 35 and 36. A binding outside 2..99 is
    // empty, so the write happens. `observed`
    const auto replace_quick_spell = [](int current, int incoming) {
        if (current < 2 || current > 99) {
            return true;
        }
        const int index = current - 2;
        if (index == 10 || index == 96 || index == 97) {
            return false;
        }
        if (index <= 5 || index == 7 || index == 8 || index == 9) {
            return incoming == 34 || incoming == 35 || incoming == 36;
        }
        return true;
    };
    const auto apply_mask = [](std::uint32_t& bits, std::uint32_t mask, bool set) {
        if (set) {
            bits |= mask;
        } else {
            bits &= ~mask;
        }
    };

    std::size_t at = 0;
    if (resume_at > 255) {
        return out;
    }
    if (resume_at >= 0) {
        at = step_at(static_cast<std::uint8_t>(resume_at));
    }
    for (int budget = kWalkBudget; at < steps.size() && budget > 0; --budget) {
        const auto& step = steps[at];
        const auto& a = step.arguments;
        ++at;
        switch (step.opcode) {
        case world::kOpcodeEnd:
            return out;
        case world::kOpcodeSpawnObjects:
            if (const auto spawn = world::parse_object_spawn(step)) {
                out.object_spawns.push_back({step.sequence, *spawn});
            }
            break;
        case world::kOpcodeCheck: {
            if (a.size() < 6) {
                break;
            }
            const int type = a[0];
            const int value = value_of(step);
            bool passes = false;
            switch (type) {
            case world::kVarQuestBit:
                passes = state.bits.contains(value);
                break;
            case world::kVarAward:
                passes = state.awards.contains(value);
                break;
            case world::kVarItem:
                passes =
                    std::find(state.items.begin(), state.items.end(), value) != state.items.end();
                break;
            case world::kVarGold:
                passes = state.gold >= value;
                break;
            case 2:
                // The class check is equality: the promotion events check
                // the exact qualifying rung, and their honorary branches
                // exist only because a different class fails it. `inferred`
                passes = state.variables[type] == value;
                break;
            default:
                passes = state.variables[type] >= value;
                break;
            }
            if (passes) {
                at = step_at(a[5]);
            }
            break;
        }
        case world::kOpcodeGive:
        case world::kOpcodeTake:
        case world::kOpcodeSet: {
            if (a.size() < 5) {
                break;
            }
            const int type = a[0];
            const int value = value_of(step);
            const bool take = step.opcode == world::kOpcodeTake;
            switch (type) {
            case world::kVarQuestBit:
                if (take) {
                    state.bits.erase(value);
                    state.resolved_quests.insert(value);
                } else {
                    state.bits.insert(value);
                }
                break;
            case world::kVarItem:
                if (take) {
                    if (const auto it = std::find(state.items.begin(), state.items.end(), value);
                        it != state.items.end()) {
                        state.items.erase(it);
                        out.taken.push_back(value);
                        out.item_changes.push_back({data::GeneratedItem{.item_id = value}, true});
                    }
                } else {
                    state.items.push_back(value);
                    out.given.push_back(value);
                    out.item_changes.push_back(
                        {data::GeneratedItem{.item_id = value, .identified = true}, false});
                }
                break;
            case world::kVarGold:
                state.gold += take ? -value : value;
                state.gold = state.gold < 0 ? 0 : state.gold;
                break;
            case world::kVarGoldFound:
                state.gold += take ? -value : value;
                state.gold = state.gold < 0 ? 0 : state.gold;
                if (!take) {
                    out.gold_found += value;
                }
                break;
            case world::kVarAward:
                if (take) {
                    state.awards.erase(value);
                } else {
                    state.awards.insert(value);
                }
                break;
            case world::kVarAutonote:
                if (take) {
                    state.autonotes.erase(value);
                } else {
                    state.autonotes.insert(value);
                }
                break;
            case world::kVarExperience:
                state.experience += take ? -value : value;
                state.experience = state.experience < 0 ? 0 : state.experience;
                break;
            case world::kVarCharacterBit:
                if (take) {
                    state.character_bits.erase(value);
                } else {
                    state.character_bits.insert(value);
                }
                break;
            case world::kVarTimerFirst:
            case world::kVarTimerFirst + 1:
            case world::kVarTimerFirst + 2:
            case world::kVarTimerFirst + 3:
            case world::kVarTimerFirst + 4:
            case world::kVarTimerFirst + 5:
                // A script stamps a moment or clears it; the walk has no
                // clock of its own, so it records which slot was touched and
                // with what, and leaves the reading in game time to callers
                // that do.
                state.timers[static_cast<std::size_t>(type - world::kVarTimerFirst)] =
                    take ? 0 : value;
                break;
            case world::kVarFood:
                state.food += take ? -value : value;
                state.food = state.food < 0 ? 0 : state.food;
                break;
            case world::kVarHitPoints:
                if (!take) {
                    out.healed_hp += value;
                }
                break;
            case world::kVarSpellPoints:
                if (!take) {
                    out.healed_sp += value;
                }
                break;
            default:
                if (!take && step.opcode == world::kOpcodeGive && type >= world::kVarStatFirst &&
                    type < world::kVarStatFirst + 7) {
                    out.stat_gains[static_cast<std::size_t>(type - world::kVarStatFirst)] += value;
                } else if (!take && step.opcode == world::kOpcodeGive &&
                           ((type >= world::kVarStatModFirst &&
                             type < world::kVarStatModFirst + 7) ||
                            (type >= world::kVarStatModAlias &&
                             type < world::kVarStatModAlias + 7))) {
                    // The seven modifiers beside the seven stored values;
                    // a script raising either raises the attribute.
                    out.stat_gains[static_cast<std::size_t>(
                        type >= world::kVarStatModAlias ? type - world::kVarStatModAlias
                                                        : type - world::kVarStatModFirst)] += value;
                } else if (!take && step.opcode == world::kOpcodeGive &&
                           ((type >= world::kVarResistFirst && type < world::kVarResistFirst + 5) ||
                            (type >= world::kVarResistModFirst &&
                             type < world::kVarResistModFirst + 5))) {
                    // **The modifiers were being dropped.** The setter writes
                    // five base words at `+0x1254` and five modifiers beside
                    // them, ids 46..50 and 51..55; the walk only knew the
                    // bases, so a script raising a resistance the other way
                    // did nothing at all.
                    const auto at = static_cast<std::size_t>(type >= world::kVarResistModFirst
                                                                 ? type - world::kVarResistModFirst
                                                                 : type - world::kVarResistFirst);
                    out.resist_gains[at] += value;
                } else if (step.opcode == world::kOpcodeSet) {
                    state.variables[type] = value;
                } else {
                    state.variables[type] += take ? -value : value;
                }
                break;
            }
            break;
        }
        case world::kOpcodeMessage:
        case world::kOpcodeLongMessage:
            // The whole index: the global bank runs past one byte's reach.
            if (!a.empty()) {
                int index = 0;
                for (std::size_t i = std::min<std::size_t>(a.size(), 4); i-- > 0;) {
                    index = index << 8 | a[i];
                }
                out.said.push_back(index);
                if (step.opcode == world::kOpcodeLongMessage || scope == "global.evt") {
                    text.message = index;
                }
            }
            break;
        case world::kOpcodeShowMessage:
            out.message = WalkOutcome::Message{text.message, static_cast<int>(step.sequence) + 1};
            return out;
        case world::kOpcodeTitle:
        case world::kOpcodeName: {
            // A single string index, read the same way as a message: opcode 5
            // names the place ("Castle Darkmoor"), opcode 35 the interactable
            // noun ("Door", "Chest", "Lever"). Each heads the dialogue, so it
            // is kept apart from `said` rather than appended.
            if (a.empty()) {
                break;
            }
            int index = 0;
            for (std::size_t i = std::min<std::size_t>(a.size(), 4); i-- > 0;) {
                index = index << 8 | a[i];
            }
            if (step.opcode == world::kOpcodeTitle) {
                out.title = index;
            } else {
                out.name = index;
            }
            break;
        }
        case world::kOpcodeSwitch: {
            // `[event u32][on/off u8]`: enable or disable another event. The
            // byte is 0 (disable) or 1 (enable) on all shipped uses. Disabled
            // ids stay disabled until a later switch re-enables them.
            if (a.size() >= 5) {
                std::uint32_t event_id = 0;
                for (int i = 3; i >= 0; --i) {
                    event_id = (event_id << 8) | a[static_cast<std::size_t>(i)];
                }
                if (a[4] == 0) {
                    state.disabled_events[scope].insert(static_cast<int>(event_id));
                } else {
                    state.disabled_events[scope].erase(static_cast<int>(event_id));
                }
            }
            break;
        }
        case world::kOpcodeEnter:
            if (a.size() >= 4) {
                std::uint32_t value = 0;
                for (int i = 3; i >= 0; --i) {
                    value = (value << 8) | a[static_cast<std::size_t>(i)];
                }
                out.building = value;
            }
            return out;
        case world::kOpcodeChest:
            if (!a.empty()) {
                out.chest = a.front();
            }
            // The steps after a chest still run: SCI-FI's obelisk event
            // grants award 61 behind its chest, which stopping here lost.
            break;
        case world::kOpcodeTravel:
            if (auto travel = world::parse_travel(step)) {
                // A zero-distance room transition prefixes the actual throne
                // counter. Stop at real travel, but let Enter select that room.
                if (travel->destination.empty() && travel->x == 0 && travel->y == 0 &&
                    travel->z == 0 && at < steps.size() && steps[at].opcode == world::kOpcodeEnter)
                    break;
                out.travel = std::move(travel);
                return out;
            }
            break;
        case world::kOpcodeDoor:
            if (a.size() >= 2) {
                out.doors.emplace_back(a[0], a[1]);
            }
            break;
        case world::kOpcodeSetFaceBits:
            if (auto change = world::parse_face_bits(step))
                out.faces.push_back(std::move(*change));
            break;
        case world::kOpcodeRetexture: {
            if (a.size() < 5) {
                break;
            }
            std::uint32_t face = 0;
            for (int i = 3; i >= 0; --i) {
                face = (face << 8) | a[static_cast<std::size_t>(i)];
            }
            std::string texture;
            for (std::size_t i = 4; i < a.size() && a[i] != 0; ++i) {
                texture += static_cast<char>(a[i]);
            }
            if (!texture.empty()) {
                out.faces.push_back({face, 0, false, texture});
                out.retextures.emplace_back(face, std::move(texture));
            }
            break;
        }
        case world::kOpcodeGenerateItem:
            if (const auto request = world::parse_script_item(step)) {
                const auto item =
                    item_generator != nullptr ? item_generator->generate(*request) : std::nullopt;
                if (!item) {
                    out.failed_items.push_back(step.sequence);
                } else if (item->item_id > 0) {
                    state.items.push_back(item->item_id);
                    out.generated_items.push_back(*item);
                    out.item_changes.push_back({*item, false});
                }
            }
            break;
        case world::kOpcodeSetDecorationEvent:
            if (const auto value = world::parse_decoration_event(step)) {
                if (decoration) {
                    out.decorations.push_back({*decoration, true, "0", value});
                } else {
                    out.failed_decorations.push_back(step.sequence);
                }
            }
            break;
        case world::kOpcodeSetDecoration:
            if (auto change = world::parse_decoration_change(step)) {
                out.decorations.push_back(std::move(*change));
            }
            break;
        case world::kOpcodeSummon:
            if (a.size() >= 15) {
                WalkOutcome::Summon summon;
                summon.slot = a[0];
                summon.variant = a[1];
                summon.count = a[2];
                const auto i32_at = [&a](std::size_t at) {
                    std::uint32_t v = 0;
                    for (int i = 3; i >= 0; --i) {
                        v = (v << 8) | a[at + static_cast<std::size_t>(i)];
                    }
                    return static_cast<std::int32_t>(v);
                };
                summon.x = i32_at(3);
                summon.y = i32_at(7);
                summon.z = i32_at(11);
                out.summons.push_back(summon);
            }
            break;
        case world::kOpcodeLaunch:
            if (auto launch = world::parse_launch(step)) {
                out.launches.push_back(*launch);
            }
            break;
        case world::kOpcodeRandomJump: {
            if (a.size() < 6) {
                break;
            }
            // One of the six slots, rolled by the state's own dice; a zero
            // slot falls through to the next step.
            state.luck ^= state.luck << 13;
            state.luck ^= state.luck >> 17;
            state.luck ^= state.luck << 5;
            const std::uint8_t slot = a[state.luck % 6];
            if (slot != 0) {
                at = step_at(slot);
            }
            break;
        }
        case world::kOpcodeAsk: {
            if (a.size() < 13) {
                break;
            }
            // The walk stops at a question; the caller returns with the
            // typed answer's verdict via `resume_at`.
            WalkOutcome::Ask ask;
            ask.prompt = static_cast<int>(a[0]) | (a[1] << 8);
            ask.answer_a = static_cast<int>(a[4]) | (a[5] << 8);
            ask.answer_b = static_cast<int>(a[8]) | (a[9] << 8);
            ask.step_on_match = a[12];
            ask.step_on_miss = at < steps.size() ? steps[at].sequence : step.sequence;
            out.ask = ask;
            return out;
        }
        case world::kOpcodeHarm:
            if (a.size() >= 6) {
                WalkOutcome::Harm harm;
                harm.target = a[0];
                harm.element = a[1];
                harm.amount = static_cast<int>(a[2]) | (a[3] << 8) | (a[4] << 16) | (a[5] << 24);
                out.harms.push_back(harm);
            }
            break;
        case world::kOpcodeSetTopic:
            if (a.size() >= 9 && a[4] < 3) {
                std::uint32_t npc = 0, topic = 0;
                for (int i = 3; i >= 0; --i) {
                    npc = (npc << 8) | a[static_cast<std::size_t>(i)];
                    topic = (topic << 8) | a[static_cast<std::size_t>(i + 5)];
                }
                state.npc_topics[{static_cast<int>(npc), a[4]}] = static_cast<int>(topic);
            }
            break;
        case world::kOpcodeMoveNpc:
            if (a.size() >= 8) {
                std::uint32_t npc = 0, place = 0;
                for (int i = 3; i >= 0; --i) {
                    npc = (npc << 8) | a[static_cast<std::size_t>(i)];
                    place = (place << 8) | a[static_cast<std::size_t>(i + 4)];
                }
                state.npc_places[static_cast<int>(npc)] = static_cast<int>(place);
            }
            break;
        case world::kOpcodeGoto:
            if (!a.empty()) {
                at = step_at(a.front());
            }
            break;
        case world::kOpcodeHeader:
            break;  // metadata rather than an executable instruction
        case world::kOpcodePlaySound:
            if (const auto sound = world::parse_script_sound(step); sound && sound->id != 0) {
                out.sounds.push_back(*sound);
            }
            break;
        case world::kOpcodePlayReaction:
            if (const auto reaction = world::parse_script_reaction(step)) {
                std::array<int, 4> members{};
                std::size_t count = 0;
                if (reaction->category <= 3) {
                    members[count++] = reaction->category;
                } else if (reaction->category == 4) {
                    members[count++] = std::clamp(state.actor, 0, 3);
                } else if (reaction->category == 5) {
                    count = members.size();
                    for (int member = 0; member < 4; ++member) {
                        members[static_cast<std::size_t>(member)] = member;
                    }
                } else {
                    members[count++] = roll_member();
                }
                for (std::size_t i = 0; i < count; ++i) {
                    const int member = members[i];
                    const int spell = reaction->sample;
                    if (!replace_quick_spell(state.quick_spells[static_cast<std::size_t>(member)],
                                             spell)) {
                        continue;
                    }
                    state.quick_spells[static_cast<std::size_t>(member)] = spell;
                    out.quick_spells.push_back({member, spell});
                }
            }
            break;
        case world::kOpcodeSetWorldGate:
            if (a.size() >= 2 && a[0] == 0) {
                state.world_gate = a[1] != 0;
                out.world_gate_changed = true;
            }
            break;
        case world::kOpcodeSetPicture:
            if (const auto picture = world::parse_script_picture(step);
                picture && !picture->name.empty()) {
                state.pictures[{picture->group, picture->slot}] = picture->name;
                out.pictures.push_back(*picture);
            }
            break;
        case world::kOpcodeSpeakNpc:
            if (const auto npc = world::parse_script_npc(step)) {
                out.dialogue_reset = true;
                out.speak_npc = static_cast<int>(*npc);
            }
            break;
        case world::kOpcodeSetGroupFlags:
            if (const auto flags = world::parse_script_group_flags(step)) {
                if (flags->slot < 0) {
                    apply_mask(state.group_flags[flags->group], flags->mask, flags->set);
                } else {
                    apply_mask(state.slot_flags[{flags->group, flags->slot}], flags->mask,
                               flags->set);
                }
                out.group_flags.push_back(*flags);
            }
            break;
        case world::kOpcodeCheckSkill:
            if (const auto check = world::parse_script_skill_check(step)) {
                const int packed =
                    check->skill < state.skills.size() ? state.skills[check->skill] : 0;
                const auto points = static_cast<std::uint32_t>(packed & 0x3f);
                const bool rank = check->selector == 0 ||
                                  (check->selector == 1 && (packed & 0x40) != 0) ||
                                  (check->selector == 2 && (packed & 0x80) != 0);
                if (rank && points >= check->points) {
                    at = step_at(check->sequence);
                }
            }
            break;
        default:
            out.unsupported.emplace_back(step.sequence, step.opcode);
            break;
        }
    }
    return out;
}

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_SCRIPT_WALK_HPP
