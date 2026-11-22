#include "game/party_event.hpp"
#include "game/save.hpp"
#include "game/script_coverage.hpp"
#include "game/skills.hpp"
#include "game/weather.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>

using namespace starhaven;
using namespace starhaven::game;
using namespace starhaven::world;

namespace {

MapScript script(const std::vector<ScriptStep>& steps) {
    std::vector<std::byte> bytes(48, std::byte{0});
    for (const auto& step : steps) {
        bytes.push_back(static_cast<std::byte>(4 + step.arguments.size()));
        bytes.push_back(static_cast<std::byte>(step.event_id & 0xffU));
        bytes.push_back(static_cast<std::byte>(step.event_id >> 8U));
        bytes.push_back(static_cast<std::byte>(step.sequence));
        bytes.push_back(static_cast<std::byte>(step.opcode));
        for (const auto byte : step.arguments) {
            bytes.push_back(static_cast<std::byte>(byte));
        }
    }
    MapScript out;
    REQUIRE(MapScript::parse(bytes, out) == MapScriptError::None);
    return out;
}

std::vector<std::uint8_t> le32(std::uint32_t value) {
    return {static_cast<std::uint8_t>(value), static_cast<std::uint8_t>(value >> 8),
            static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 24)};
}

std::vector<std::uint8_t> sound_args(std::uint32_t id, std::int32_t a, std::int32_t b) {
    auto args = le32(id);
    const auto first = le32(static_cast<std::uint32_t>(a));
    const auto second = le32(static_cast<std::uint32_t>(b));
    args.insert(args.end(), first.begin(), first.end());
    args.insert(args.end(), second.begin(), second.end());
    return args;
}

}  // namespace

TEST_CASE("sound, reaction, gate, picture, npc, and group instructions change walk state",
          "[script-commands]") {
    const auto events = script({
        {1, 0, kOpcodePlaySound, sound_args(0, 1, 2)},
        {1, 1, kOpcodePlaySound, sound_args(26, -1800, 13500)},
        {1, 2, kOpcodePlayReaction, {2, 17}},
        {1, 3, kOpcodePlayReaction, {6, 9}},
        {1, 4, kOpcodeSetWorldGate, {1, 1}},
        {1, 5, kOpcodeSetWorldGate, {0, 1}},
        {1, 6, kOpcodeSetPicture, {4, 0, 0, 0, 42, 0, 0, 0, 'T', '1', 's', 'w', 'B', 'u', 0}},
        {1, 7, kOpcodeSpeakNpc, {11, 0, 0, 0}},
        {1, 8, kOpcodeSetGroupFlags, {1, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 0x00, 0x20, 0, 0, 1}},
        {1, 9, kOpcodeEnd, {}},
    });
    WalkState state;
    state.luck = 0;
    const auto outcome = walk_event(events, 1, state);
    REQUIRE(outcome.unsupported.empty());
    REQUIRE(outcome.sounds.size() == 1);
    REQUIRE(outcome.sounds[0].id == 26);
    REQUIRE(outcome.sounds[0].param_a == -1800);
    REQUIRE(outcome.quick_spells.size() == 2);
    REQUIRE(outcome.quick_spells[0].member == 2);
    REQUIRE(outcome.quick_spells[0].spell == 17);
    REQUIRE(outcome.quick_spells[1].member == static_cast<int>(state.luck % 4));
    REQUIRE(outcome.quick_spells[1].spell == 9);
    REQUIRE(state.world_gate);
    REQUIRE(outcome.world_gate_changed);
    REQUIRE(state.pictures[{4, 42}] == "T1swBu");
    REQUIRE(outcome.dialogue_reset);
    REQUIRE(outcome.speak_npc == 11);
    REQUIRE(state.group_flags[1] == 0x2000);

    WalkState again;
    const auto untouched = walk_event(script({{1, 0, kOpcodeSetWorldGate, {2, 1}},
                                              {1, 1, kOpcodePlaySound, {1}},
                                              {1, 2, kOpcodeEnd, {}}}),
                                      1, again);
    REQUIRE(untouched.unsupported.empty());
    REQUIRE(untouched.sounds.empty());
    REQUIRE_FALSE(again.world_gate);
    REQUIRE_FALSE(untouched.acted());
}

TEST_CASE("the in-world gate lets the arrow keys shove the weather drift", "[script-commands]") {
    int drift = 4;
    nudge_weather(drift, true, false, false);
    REQUIRE(drift == 14);
    nudge_weather(drift, false, true, false);
    REQUIRE(drift == 4);
    nudge_weather(drift, true, true, false);
    REQUIRE(drift == 4);
    nudge_weather(drift, true, false, true);
    REQUIRE(drift == 4);
    nudge_weather(drift, false, false, false);
    REQUIRE(drift == 4);
}

TEST_CASE("opcode 8 binds a quick spell only when the current binding allows it",
          "[script-commands]") {
    const auto bind = [](std::uint8_t category, std::uint8_t spell) {
        return script({{1, 0, kOpcodePlayReaction, {category, spell}}, {1, 1, kOpcodeEnd, {}}});
    };
    WalkState open;
    const auto first = walk_event(bind(0, 9), 1, open);
    REQUIRE(first.quick_spells.size() == 1);
    REQUIRE(open.quick_spells[0] == 9);

    WalkState held;
    held.quick_spells[0] = 12;
    REQUIRE(walk_event(bind(0, 9), 1, held).quick_spells.empty());
    REQUIRE(held.quick_spells[0] == 12);

    WalkState restricted;
    restricted.quick_spells[1] = 2;
    REQUIRE(walk_event(bind(1, 9), 1, restricted).quick_spells.empty());
    REQUIRE(walk_event(bind(1, 34), 1, restricted).quick_spells.size() == 1);
    REQUIRE(restricted.quick_spells[1] == 34);

    std::array<Character, 4> party{};
    party[2].quick_spell = 12;
    ScriptContinuation request;
    request.event = 1;
    request.map = "d17.evt";
    WalkState live;
    const auto outcome = walk_party_event(bind(2, 9), request, live, party, 0);
    REQUIRE(outcome.quick_spells.empty());
    REQUIRE(live.quick_spells[2] == 12);
}

TEST_CASE("a skill check jumps only when the acting member's points and rank qualify",
          "[script-commands]") {
    std::vector<std::uint8_t> check{26, 0, 8, 0, 0, 0, 3};
    const auto events = script({
        {1, 0, kOpcodeCheckSkill, check},
        {1, 1, kOpcodeGive, {kVarGold, 1, 0, 0, 0}},
        {1, 2, kOpcodeEnd, {}},
        {1, 3, kOpcodeGive, {kVarGold, 5, 0, 0, 0}},
        {1, 4, kOpcodeEnd, {}},
    });
    WalkState low;
    low.skills[26] = 7;
    REQUIRE(walk_event(events, 1, low).gold_found == 0);
    REQUIRE(low.gold == 1);

    WalkState enough;
    enough.skills[26] = 8;
    REQUIRE(walk_event(events, 1, enough).unsupported.empty());
    REQUIRE(enough.gold == 5);

    WalkState expert_only;
    expert_only.skills[26] = 8 | 0x40;
    check[1] = 2;
    const auto ranked = script({
        {1, 0, kOpcodeCheckSkill, check},
        {1, 1, kOpcodeGive, {kVarGold, 1, 0, 0, 0}},
        {1, 2, kOpcodeEnd, {}},
        {1, 3, kOpcodeGive, {kVarGold, 5, 0, 0, 0}},
        {1, 4, kOpcodeEnd, {}},
    });
    REQUIRE(walk_event(ranked, 1, expert_only).unsupported.empty());
    REQUIRE(expert_only.gold == 1);

    std::array<Character, 4> party{};
    party[1].skills["Perception"] = 8;
    party[1].class_name = "Archer";
    ScriptContinuation request;
    request.event = 1;
    request.map = "t7.evt";
    WalkState live;
    const auto outcome = walk_party_event(events, request, live, party, 1);
    REQUIRE(outcome.unsupported.empty());
    REQUIRE(live.gold == 5);
    REQUIRE(live.actor == 1);
    REQUIRE(live.skills[skill_id("Perception")] == 8);
}

TEST_CASE("the seven command opcodes are dispatched and a truncated record stays short",
          "[script-commands]") {
    for (const auto opcode :
         {kOpcodePlaySound, kOpcodePlayReaction, kOpcodeSetWorldGate, kOpcodeSetPicture,
          kOpcodeSpeakNpc, kOpcodeSetGroupFlags, kOpcodeCheckSkill}) {
        const auto info = script_opcode_coverage(opcode);
        REQUIRE(info.dispatch == ScriptDispatch::Handled);
        REQUIRE(original_opcode_has_handler(opcode));
        WalkState state;
        const auto events = script({{1, 0, opcode, {}}});
        REQUIRE(walk_event(events, 1, state).unsupported.empty());
    }
}

TEST_CASE("world gate, pictures, and group masks survive a save", "[script-commands]") {
    SaveState state;
    state.map_file = "out01.odm";
    state.party[0].name = "A";
    state.party[1].name = "B";
    state.party[2].name = "C";
    state.party[3].name = "D";
    state.world_gate = true;
    state.pictures["oute2.odm"][{53, 42}] = "T1swBu";
    state.group_flags[1] = 0x2000;
    state.slot_flags[{1, 3}] = 0x20;
    SaveState loaded;
    REQUIRE(parse_save(save_text(state), loaded));
    REQUIRE(loaded.world_gate);
    REQUIRE(loaded.pictures["oute2.odm"][{53, 42}] == "T1swBu");
    REQUIRE(loaded.group_flags[1] == 0x2000);
    REQUIRE(loaded.slot_flags[{1, 3}] == 0x20);
}
