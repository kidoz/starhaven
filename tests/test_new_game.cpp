#include "core/data/interface_strings.hpp"
#include "game/new_game.hpp"

#include <catch2/catch_test_macros.hpp>

#include <numbers>
#include <string>
#include <string_view>

#include "game/player.hpp"  // kEyeHeight
#include "game/shop.hpp"    // kStartingGold

using namespace starhaven::game;
using starhaven::Mm6Random;

namespace {

// A dealt party without the name table: classes, faces and names set by
// hand, the numbers from the engine's own roller and deriver.
std::array<Character, 4> dealt_party() {
    std::array<Character, 4> party;
    Mm6Random random{7};
    const std::array<std::string_view, 4> classes{"Knight", "Cleric", "Sorcerer", "Archer"};
    for (std::size_t i = 0; i < party.size(); ++i) {
        Character& who = party[i];
        who.class_name = std::string(classes[i]);
        who.face = static_cast<int>(3 * i + 2) % kFaceCount;
        who.name = std::string("Member ") + std::to_string(i + 1);
        roll_attributes(who, random);
        derive_start(who);
    }
    return party;
}

// A seed the builder must leave untouched when it refuses a party.
SaveState marked_seed() {
    SaveState state;
    state.map_file = "sentinel";
    state.gold = 12345;
    return state;
}

}  // namespace

TEST_CASE("a complete party is ready and the seed carries the traced start", "[new_game]") {
    const auto party = dealt_party();
    REQUIRE(party_ready(party));

    SaveState seed = marked_seed();
    REQUIRE(make_new_game_state(party, true, seed));

    REQUIRE(seed.map_file == std::string(kNewGameMap));
    REQUIRE(seed.x == kNewGameX);
    REQUIRE(seed.y == kNewGameHeight + kEyeHeight);
    REQUIRE(seed.z == kNewGameZ);
    const auto forward = starhaven::render::camera_forward(seed.yaw, seed.pitch);
    REQUIRE(std::abs(forward.x) < 0.0001f);
    REQUIRE(forward.z > 0.999f);
    REQUIRE(seed.pitch == 0.0f);
    REQUIRE(seed.minutes == 540);
    REQUIRE(seed.gold == kStartingGold);
    REQUIRE(seed.food == kStartingFood);
    REQUIRE(seed.bank_gold == 0);
    REQUIRE(seed.remembered.empty());
    REQUIRE(seed.bits.size() == 1);
    REQUIRE(seed.bits.count(81) == 1);
    REQUIRE(seed.packs[0].size() == 1);
    REQUIRE(seed.packs[0].front().item_id == 505);
    REQUIRE(seed.packs[0].front().width == 2);
    REQUIRE(seed.packs[0].front().height == 2);
    for (std::size_t i = 0; i < party.size(); ++i) {
        REQUIRE(seed.party[i].name == party[i].name);
        REQUIRE(seed.party[i].class_name == party[i].class_name);
        REQUIRE(seed.party[i].hit_points == party[i].hit_points);
        REQUIRE(seed.party[i].max_spell_points == party[i].max_spell_points);
    }
}

TEST_CASE("the opening quest's letter is the only thing the flag adds", "[new_game]") {
    SaveState plain = marked_seed();
    REQUIRE(make_new_game_state(dealt_party(), false, plain));
    REQUIRE(plain.bits.empty());
    REQUIRE(plain.packs[0].empty());
    REQUIRE(plain.gold == kStartingGold);
}

TEST_CASE("an unfinished member keeps the world closed and the seed untouched", "[new_game]") {
    const auto rejected = [](const std::array<Character, 4>& party) {
        SaveState seed = marked_seed();
        REQUIRE_FALSE(party_ready(party));
        REQUIRE_FALSE(make_new_game_state(party, true, seed));
        REQUIRE(seed.map_file == "sentinel");
        REQUIRE(seed.gold == 12345);
    };

    rejected([] {
        auto party = dealt_party();
        party[0].name.clear();
        return party;
    }());
    rejected([] {
        auto party = dealt_party();
        party[1].face = -1;
        return party;
    }());
    rejected([] {
        auto party = dealt_party();
        party[1].face = kFaceCount;
        return party;
    }());
    rejected([] {
        auto party = dealt_party();
        party[2].class_name = "Lich";
        return party;
    }());
    rejected([] {
        auto party = dealt_party();
        party[2].attributes[0] = 0;
        return party;
    }());
    rejected([] {
        auto party = dealt_party();
        party[3].hit_points = 0;
        return party;
    }());
    rejected([] {
        auto party = dealt_party();
        party[3].max_hit_points = 0;
        return party;
    }());
    rejected([] {
        auto party = dealt_party();
        party[3].hit_points = party[3].max_hit_points + 1;
        return party;
    }());
    // A non-caster begins with no spell points at all; a caster, with some.
    rejected([] {
        auto party = dealt_party();
        party[0].max_spell_points = 5;
        return party;
    }());
    rejected([] {
        auto party = dealt_party();
        party[1].max_spell_points = 0;
        party[1].spell_points = 0;
        return party;
    }());
}

TEST_CASE("confirming twice rebuilds the same seed, never a second letter", "[new_game]") {
    const auto party = dealt_party();

    SaveState first;
    REQUIRE(make_new_game_state(party, true, first));
    SaveState second;
    REQUIRE(make_new_game_state(party, true, second));

    REQUIRE(first.bits.size() == second.bits.size());
    REQUIRE(first.packs[0].size() == second.packs[0].size());
    REQUIRE(first.gold == second.gold);
    REQUIRE(first.packs[0].front().item_id == second.packs[0].front().item_id);
}

TEST_CASE("the seed round-trips through the save format it is shaped as", "[new_game]") {
    const auto party = dealt_party();
    SaveState seed;
    REQUIRE(make_new_game_state(party, true, seed));

    SaveState parsed;
    REQUIRE(parse_save(save_text(seed), parsed));
    REQUIRE(parsed.map_file == std::string(kNewGameMap));
    REQUIRE(parsed.gold == kStartingGold);
    REQUIRE(parsed.food == kStartingFood);
    REQUIRE(parsed.bits.count(81) == 1);
    REQUIRE(parsed.packs[0].size() == 1);
    REQUIRE(parsed.packs[0].front().item_id == 505);
    REQUIRE(parsed.party[0].name == party[0].name);
    REQUIRE(parsed.party[3].max_hit_points == party[3].max_hit_points);
}

TEST_CASE("game directions agree with the north-up map and picking rays", "[new_game]") {
    using namespace starhaven::render;
    const std::array<Vec3, 4> directions{{{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}}};
    SceneRenderer scene(640, 480, {8, 8, 460, 344});
    for (int i = 0; i < 4; ++i) {
        Camera c;
        c.position = {kNewGameX, 320, kNewGameZ};
        c.yaw = yaw_from_facing(i * 512);
        const auto right = directions[(i + 3) % 4];
        CHECK(dot(c.forward(), directions[i]) > 0.999f);
        CHECK(dot(c.right(), right) > 0.999f);
        scene.begin(c, {});
        ScreenVertex p;
        const auto marker = directions[i] * 500 + right * 100;
        REQUIRE(scene.project_point(c.position + marker, p));
        CHECK(p.x > 238);
        CHECK(dot(normalize(scene.ray(p.x, p.y)), normalize(marker)) > 0.999f);
    }
}

TEST_CASE("creation spends a shared budget and protects class skills", "[new_game]") {
    auto draft = starting_draft({}, false);
    CHECK(draft.remaining() == 50);
    REQUIRE_FALSE(draft.ready());
    REQUIRE(draft.members[0].class_name == "Paladin");
    CHECK(draft.members[0].attributes[0] == 14);
    REQUIRE(draft.adjust(0, 0, -1));
    REQUIRE(draft.adjust(0, 0, -1));
    CHECK_FALSE(draft.adjust(0, 0, -1));
    CHECK(draft.remaining() == 52);
    REQUIRE(draft.change_class(0, 0));
    CHECK(draft.remaining() == 50);
    CHECK_FALSE(draft.toggle_skill(0, skill_id("Sword")));
    CHECK_FALSE(draft.toggle_skill(0, skill_id("Fire")));
    REQUIRE(draft.toggle_skill(0, skill_id("Dagger")));
    REQUIRE(draft.toggle_skill(0, skill_id("Shield")));
    CHECK_FALSE(draft.toggle_skill(0, skill_id("Bow")));
    REQUIRE(draft.adjust(0, 0, 1));
    CHECK(draft.members[0].skills.size() == 4);
    REQUIRE(draft.toggle_skill(0, skill_id("Shield")));
    CHECK(draft.members[0].skills.size() == 3);
    REQUIRE(draft.change_class(0, 2));
    CHECK(draft.members[0].skills.size() == 2);
    CHECK(draft.members[0].attributes[0] == 7);
    CHECK(draft.remaining() == 50);
    CHECK(draft.members[0].known_spells.empty());
}

TEST_CASE("preset needs four names and four legal skills per seat", "[new_game]") {
    auto draft = starting_draft({});
    CHECK(draft.remaining() == 0);
    REQUIRE_FALSE(draft.ready());
    for (auto& who : draft.members)
        who.name = "Ready";
    REQUIRE(draft.ready());
    CHECK_FALSE(draft.adjust(0, 0, 1));
    REQUIRE(draft.adjust(0, 0, -1));
    CHECK_FALSE(draft.ready());
    REQUIRE(draft.adjust(3, 3, 1));
    CHECK(draft.ready());
    draft.members[3].skills.erase("Fire");
    draft.members[3].skills["Body"] = 1;
    CHECK_FALSE(draft.ready());
}

TEST_CASE("loading midnight retains the original clock and heading", "[new_game]") {
    SaveState seed;
    REQUIRE(make_new_game_state(dealt_party(), false, seed));
    seed.minutes = 0;
    seed.yaw = 0.25f;
    SaveState parsed;
    REQUIRE(parse_save(save_text(seed), parsed));
    CHECK(parsed.minutes == 0);
    CHECK(parsed.yaw == seed.yaw);
}

TEST_CASE("a class change cancels refunds without creating free points", "[new_game]") {
    auto draft = starting_draft({}, false);
    REQUIRE(draft.adjust(0, 0, -1));
    REQUIRE(draft.adjust(0, 0, -1));
    for (std::size_t attribute = 0; attribute < 4; ++attribute)
        for (int point = 0; point < 10; ++point)
            REQUIRE(draft.adjust(1, attribute, 1));
    for (int point = 0; point < 12; ++point)
        REQUIRE(draft.adjust(2, 0, 1));
    REQUIRE(draft.remaining() == 0);
    REQUIRE(draft.change_class(0, 0));
    REQUIRE(draft.remaining() == -2);
    CHECK_FALSE(draft.adjust(3, 0, 1));
    REQUIRE(draft.adjust(2, 0, -1));
    REQUIRE(draft.adjust(2, 0, -1));
    CHECK(draft.remaining() == 0);
}

TEST_CASE("Quick Start uses the four localized seats and the preset skill choices", "[new_game]") {
    starhaven::data::TextTable table;
    REQUIRE(starhaven::data::TextTable::parse_body("506\tOne\n507\tTwo\n508\tThree\n509\tFour\n",
                                                   table) == starhaven::data::TextTableError::None);
    starhaven::data::InterfaceStrings words;
    REQUIRE(starhaven::data::InterfaceStrings::parse(table, words) ==
            starhaven::data::InterfaceStringsError::None);
    const auto draft = starting_draft(words);
    REQUIRE(draft.ready());
    CHECK(draft.members[0].name == "One");
    CHECK(draft.members[3].name == "Four");
    CHECK(draft.members[0].face == 0);
    CHECK(draft.members[1].face == 11);
    CHECK(draft.members[2].face == 9);
    CHECK(draft.members[3].face == 7);
    CHECK(draft.members[1].attributes[4] == 17);
    CHECK(draft.members[1].attributes[5] == 13);
    CHECK(draft.members[1].skills.contains("Perception"));
    CHECK(draft.members[2].skills.contains("Mind"));
    CHECK(draft.members[3].skills.contains("Meditation"));
    CHECK(starting_draft(words, false).remaining() == 50);
}
