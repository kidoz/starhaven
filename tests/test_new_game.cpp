#include "core/data/interface_strings.hpp"
#include "core/data/item_generation.hpp"
#include "core/data/item_stats.hpp"
#include "core/data/text_table.hpp"
#include "game/new_game.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include "game/player.hpp"  // kEyeHeight
#include "game/shop.hpp"    // kStartingGold

using namespace starhaven::game;
namespace assets = starhaven::assets;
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

// Synthetic ITEMS.TXT rows 0..505 with realistic equip strings for the gear
// and dummy icon names (AssetCache without archives yields 1-cell icons).
starhaven::data::ItemStatsTable synthetic_items() {
    std::string body = "Item #\tPic File\tName\tValue\tEquip Stat\tSkill Group\tMod1\tMod2\n";
    for (int id = 0; id <= 505; ++id) {
        std::string equip = "other";
        switch (id) {
        case 1:
        case 15:
        case 23:
        case 50:
        case 58:
            equip = "weapon";
            break;
        case 31:
            equip = "weapon1or2";
            break;
        case 61:
            equip = "weapon2";
            break;
        case 47:
            equip = "missile";
            break;
        case 66:
        case 71:
        case 76:
            equip = "armor";
            break;
        case 84:
            equip = "shield";
            break;
        case 301:
        case 312:
        case 323:
        case 334:
        case 345:
        case 356:
        case 367:
            equip = "book";
            break;
        case 160:
        case 161:
        case 162:
            equip = "herb";
            break;
        case 163:
            equip = "bottle";
            break;
        case 120:
        case 121:
            equip = "ring";
            break;
        default:
            break;
        }
        body += std::to_string(id) + "\ticon" + std::to_string(id) + "\tItem " +
                std::to_string(id) + "\t10\t" + equip + "\tMisc\t0\t0\n";
    }
    starhaven::data::TextTable table;
    REQUIRE(starhaven::data::TextTable::parse_body(body, table) ==
            starhaven::data::TextTableError::None);
    starhaven::data::ItemStatsTable items;
    REQUIRE(starhaven::data::ItemStatsTable::parse(table, items) ==
            starhaven::data::ItemStatsError::None);
    return items;
}

starhaven::data::RandomItemTable synthetic_random_items() {
    std::string body = "Random items\nItem #\tPic File\t1\t2\t3\t4\t5\t6\n";
    for (int id = 0; id <= 505; ++id) {
        const char* w = (id == 120 || id == 121) ? "10\t10\t10\t10\t10\t10" : "0\t0\t0\t0\t0\t0";
        body += std::to_string(id) + "\tpic" + std::to_string(id) + "\t" + w + "\n";
    }
    body += "\nBonus chance by level %\t\t1\t2\t3\t4\t5\t6\n"
            "\tStandard\t0\t0\t0\t0\t0\t0\n"
            "\tSpecial\t0\t0\t0\t0\t0\t0\n"
            "Weapons\tSpecial %\t0\t0\t0\t0\t0\t0\n";
    starhaven::data::TextTable table;
    REQUIRE(starhaven::data::TextTable::parse_body(body, table) ==
            starhaven::data::TextTableError::None);
    starhaven::data::RandomItemTable out;
    REQUIRE(starhaven::data::RandomItemTable::parse(table, out) ==
            starhaven::data::RandomItemError::None);
    return out;
}

struct TestGeneration {
    starhaven::data::RandomItemTable random_items;
    starhaven::data::StandardBonusTable standard_bonuses;
    starhaven::data::SpecialBonusTable special_bonuses;

    StarterGenerationTables tables() const {
        return {random_items, standard_bonuses, special_bonuses};
    }
};

TestGeneration make_test_generation() {
    TestGeneration gen;
    gen.random_items = synthetic_random_items();
    starhaven::data::TextTable table;
    REQUIRE(starhaven::data::TextTable::parse_body(
                "Standard bonuses\n"
                "Bonus Stat\tOf Name\tArm\tShld\tHelm\tBelt\tCape\tGaunt\tBoot\tRing\tAmul\n"
                "\nMight\tof Might\t10\t10\t10\t10\t10\t10\t10\t10\t10\n"
                "\n\tBonus range\n\tlvl\tmin\tmax\n"
                "\t1\t0\t0\n\t2\t1\t5\n\t3\t3\t8\n\t4\t6\t12\n\t5\t10\t17\n\t6\t15\t25\n",
                table) == starhaven::data::TextTableError::None);
    REQUIRE(starhaven::data::StandardBonusTable::parse(table, gen.standard_bonuses) ==
            starhaven::data::StandardBonusError::None);
    REQUIRE(starhaven::data::TextTable::parse_body(
                "Special bonuses\n"
                "Bonus Stat\tName Add\tW1\tW2\tMiss\tArm\tShld\tHelm\tBelt\tCape\tGaunt\tBoot"
                "\tRing\tAmul\tValue\tLvl\tDescription\n"
                "\nProtects\tof Protection\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0"
                "\t100\tB\tfixture\n",
                table) == starhaven::data::TextTableError::None);
    REQUIRE(starhaven::data::SpecialBonusTable::parse(table, gen.special_bonuses) ==
            starhaven::data::SpecialBonusError::None);
    return gen;
}

bool pack_has_one_starter_ring(const std::vector<PackedItem>& pack) {
    int count = 0;
    for (const auto& item : pack)
        if (item.item_id == 120 || item.item_id == 121)
            ++count;
    return count == 1 && !pack.empty() &&
           (pack.front().item_id == 120 || pack.front().item_id == 121) &&
           pack.front().standard_bonus == 0 && pack.front().special_bonus == 0;
}

starhaven::data::InterfaceStrings seat_words() {
    starhaven::data::TextTable table;
    REQUIRE(starhaven::data::TextTable::parse_body("506\tOne\n507\tTwo\n508\tThree\n509\tFour\n",
                                                   table) == starhaven::data::TextTableError::None);
    starhaven::data::InterfaceStrings words;
    REQUIRE(starhaven::data::InterfaceStrings::parse(table, words) ==
            starhaven::data::InterfaceStringsError::None);
    return words;
}

std::vector<int> sorted_pack_ids(const std::vector<PackedItem>& items) {
    std::vector<int> ids;
    ids.reserve(items.size());
    for (const auto& item : items) {
        ids.push_back(item.item_id);
        REQUIRE(item.identified);
        REQUIRE_FALSE(item.broken);
    }
    std::ranges::sort(ids);
    return ids;
}

int pack_count(const std::vector<PackedItem>& items, int item_id) {
    int count = 0;
    for (const auto& item : items)
        if (item.item_id == item_id)
            ++count;
    return count;
}

bool pack_has_herb_only_once(const std::vector<PackedItem>& items) {
    int herbs = 0;
    for (const auto& item : items)
        if (item.item_id >= 160 && item.item_id <= 162)
            ++herbs;
    return herbs == 1;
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

TEST_CASE("Quick Start wears observed skill gear and learns school spell one", "[new_game]") {
    const auto items = synthetic_items();
    const auto gen = make_test_generation();
    assets::AssetCache cache;
    const auto draft = starting_draft(seat_words());
    REQUIRE(draft.ready());

    SaveState state;
    REQUIRE(start_campaign(draft, true, items, gen.tables(), cache, state, true, 1234));

    // Seat 0: Paladin with Sword, Shield, Chain and Spirit (+ Letter).
    const auto& seat0 = state.party[0];
    CHECK(seat0.equipped[static_cast<std::size_t>(Slot::Weapon)] == 1);
    CHECK(seat0.equipped[static_cast<std::size_t>(Slot::Shield)] == 84);
    CHECK(seat0.equipped[static_cast<std::size_t>(Slot::Armor)] == 71);
    CHECK(seat0.known_spells == std::set<int>{45});
    CHECK(pack_has_one_starter_ring(state.packs[0]));
    CHECK(state.packs[0].size() == 3);
    CHECK(pack_count(state.packs[0], 345) == 1);
    CHECK(pack_count(state.packs[0], 505) == 1);

    // Seat 1: Archer with Axe (skill 3) then Bow (skill 5): Crossbow takes the
    // StarHaven weapon slot and displaces the Hand Axe into the pack.
    const auto& seat1 = state.party[1];
    CHECK(seat1.equipped[static_cast<std::size_t>(Slot::Weapon)] == 47);
    CHECK(seat1.known_spells == std::set<int>{12});
    const auto pack1 = sorted_pack_ids(state.packs[1]);
    REQUIRE(pack1.size() == 5);
    CHECK(pack_has_one_starter_ring(state.packs[1]));
    CHECK(pack_count(state.packs[1], 23) == 1);
    CHECK(pack_count(state.packs[1], 23) == 1);
    CHECK(pack_count(state.packs[1], 312) == 1);
    CHECK(pack_count(state.packs[1], 163) == 1);
    CHECK(pack_has_herb_only_once(state.packs[1]));

    // Seat 2: Cleric with Mace, Body, Mind and Meditation.
    const auto& seat2 = state.party[2];
    CHECK(seat2.equipped[static_cast<std::size_t>(Slot::Weapon)] == 50);
    CHECK(seat2.known_spells == std::set<int>{56, 67});
    CHECK(pack_count(state.packs[2], 356) == 1);
    CHECK(pack_count(state.packs[2], 367) == 1);
    CHECK(pack_count(state.packs[2], 163) == 1);
    CHECK(pack_has_herb_only_once(state.packs[2]));
    CHECK(pack_has_one_starter_ring(state.packs[2]));
    CHECK(state.packs[2].size() == 5);

    // Seat 3: Sorcerer with Dagger, Fire, Water and Meditation. Fire starts
    // knowing Torch Light (1), not First Aid (68).
    const auto& seat3 = state.party[3];
    CHECK(seat3.equipped[static_cast<std::size_t>(Slot::Weapon)] == 15);
    CHECK(seat3.known_spells == std::set<int>{1, 23});
    CHECK(pack_count(state.packs[3], 301) == 1);
    CHECK(pack_count(state.packs[3], 323) == 1);
    CHECK(pack_count(state.packs[3], 163) == 1);
    CHECK(pack_has_herb_only_once(state.packs[3]));
    CHECK(pack_count(state.packs[3], 505) == 0);
    CHECK(pack_has_one_starter_ring(state.packs[3]));
    CHECK(state.packs[3].size() == 5);

    // Equipped gear and known spells survive the save format round-trip.
    SaveState parsed;
    REQUIRE(parse_save(save_text(state), parsed));
    for (std::size_t m = 0; m < 4; ++m) {
        CHECK(parsed.party[m].equipped == state.party[m].equipped);
        CHECK(parsed.party[m].known_spells == state.party[m].known_spells);
        CHECK(sorted_pack_ids(parsed.packs[m]) == sorted_pack_ids(state.packs[m]));
    }
}

TEST_CASE("Custom editor equips a Club and packs every skill grant", "[new_game]") {
    const auto items = synthetic_items();
    const auto gen = make_test_generation();
    assets::AssetCache cache;
    const auto draft = starting_draft(seat_words());

    SaveState state;
    REQUIRE(start_campaign(draft, true, items, gen.tables(), cache, state, false, 99));
    for (std::size_t m = 0; m < 4; ++m) {
        CHECK(state.party[m].equipped[static_cast<std::size_t>(Slot::Weapon)] == 58);
        for (std::size_t s = 0; s < kSlotCount; ++s)
            if (s != static_cast<std::size_t>(Slot::Weapon))
                CHECK(state.party[m].equipped[s] == 0);
    }
    CHECK(pack_has_one_starter_ring(state.packs[0]));
    CHECK(state.packs[0].size() == 6);
    for (int id : {1, 71, 84, 345, 505})
        CHECK(pack_count(state.packs[0], id) == 1);
    CHECK(pack_count(state.packs[1], 23) == 1);
    CHECK(pack_count(state.packs[1], 47) == 1);
    CHECK(pack_count(state.packs[1], 312) == 1);
    CHECK(pack_has_one_starter_ring(state.packs[1]));
    CHECK(state.packs[1].size() == 6);

    // Without the opening quest flag, seat 0 gets no letter.
    SaveState plain;
    REQUIRE(start_campaign(draft, false, items, gen.tables(), cache, plain, false, 99));
    CHECK(plain.bits.empty());
    CHECK(pack_count(plain.packs[0], 505) == 0);
}

TEST_CASE("Starter equipment covers staff, leather, spear and shield", "[new_game]") {
    const auto items = synthetic_items();
    const auto gen = make_test_generation();
    assets::AssetCache cache;
    auto draft = starting_draft(seat_words(), false);
    // Sorcerer: granted Dagger and Fire, elective Staff and Leather.
    REQUIRE(draft.change_class(0, 2));
    REQUIRE(draft.toggle_skill(0, skill_id("Staff")));
    REQUIRE(draft.toggle_skill(0, skill_id("Leather")));
    // Knight: granted Sword and Leather, elective Spear and Shield.
    REQUIRE(draft.change_class(1, 0));
    REQUIRE(draft.toggle_skill(1, skill_id("Spear")));
    REQUIRE(draft.toggle_skill(1, skill_id("Shield")));
    for (const std::size_t m : {std::size_t{2}, std::size_t{3}})
        for (int s = 0; s < 31 && draft.members[m].skills.size() < 4; ++s)
            (void)draft.toggle_skill(m, s);
    for (std::size_t pass = 0; pass < 10 && draft.remaining() > 0; ++pass)
        for (std::size_t m = 0; m < 4 && draft.remaining() > 0; ++m)
            for (std::size_t a = 0; a < kAttributeCount && draft.remaining() > 0; ++a)
                while (draft.remaining() > 0 && draft.adjust(m, a, 1)) {
                }
    REQUIRE(draft.remaining() == 0);
    REQUIRE(draft.ready());

    SaveState state;
    REQUIRE(start_campaign(draft, true, items, gen.tables(), cache, state, false, 7));
    CHECK(state.party[0].equipped[static_cast<std::size_t>(Slot::Weapon)] == 58);
    CHECK(pack_count(state.packs[0], 61) == 1);   // Staff
    CHECK(pack_count(state.packs[0], 66) == 1);   // Leather Armor
    CHECK(pack_count(state.packs[0], 15) == 1);   // Dagger
    CHECK(pack_count(state.packs[0], 301) == 1);  // Flame Arrow book
    CHECK(state.party[0].known_spells == std::set<int>{1});
    CHECK(pack_count(state.packs[1], 31) == 1);  // Spear
    CHECK(pack_count(state.packs[1], 84) == 1);  // Wooden Shield
    CHECK(pack_count(state.packs[1], 1) == 1);   // Longsword
}

TEST_CASE("Starter grants roll herbs deterministically per seed", "[new_game]") {
    const auto items = synthetic_items();
    const auto gen = make_test_generation();
    assets::AssetCache cache;
    const auto draft = starting_draft(seat_words());

    SaveState first;
    SaveState second;
    REQUIRE(start_campaign(draft, true, items, gen.tables(), cache, first, false, 777));
    REQUIRE(start_campaign(draft, true, items, gen.tables(), cache, second, false, 777));
    for (std::size_t m = 0; m < 4; ++m)
        CHECK(sorted_pack_ids(first.packs[m]) == sorted_pack_ids(second.packs[m]));

    bool saw_variant = false;
    const auto base = sorted_pack_ids(first.packs[1]);
    for (std::uint32_t seed = 1; seed <= 24; ++seed) {
        SaveState rolled;
        REQUIRE(start_campaign(draft, true, items, gen.tables(), cache, rolled, false, seed));
        CHECK(pack_has_herb_only_once(rolled.packs[1]));
        for (std::size_t m = 0; m < 4; ++m)
            CHECK(pack_has_one_starter_ring(rolled.packs[m]));
        const auto ids = sorted_pack_ids(rolled.packs[1]);
        if (ids != base)
            saw_variant = true;
    }
    CHECK(saw_variant);
}

TEST_CASE("Starter item failure leaves the output seed untouched", "[new_game]") {
    const auto full_items = synthetic_items();
    const auto gen = make_test_generation();
    assets::AssetCache cache;
    const auto draft = starting_draft(seat_words());

    const starhaven::data::ItemStatsTable empty_items;
    SaveState out = marked_seed();
    CHECK_FALSE(start_campaign(draft, true, empty_items, gen.tables(), cache, out, true));
    CHECK(out.map_file == "sentinel");
    CHECK(out.gold == 12345);

    // Table stops at row 20: Longsword (1) is present but Shield (84) is not.
    starhaven::data::TextTable table;
    std::string body = "Item #\tPic File\tName\tValue\tEquip Stat\tSkill Group\tMod1\tMod2\n";
    for (int id = 0; id <= 20; ++id)
        body += std::to_string(id) + "\ticonN\tItem\t10\tweapon\tSword\t0\t0\n";
    REQUIRE(starhaven::data::TextTable::parse_body(body, table) ==
            starhaven::data::TextTableError::None);
    starhaven::data::ItemStatsTable short_items;
    REQUIRE(starhaven::data::ItemStatsTable::parse(table, short_items) ==
            starhaven::data::ItemStatsError::None);
    CHECK_FALSE(start_campaign(draft, true, short_items, gen.tables(), cache, out, true));
    CHECK(out.map_file == "sentinel");
    CHECK(out.packs[0].empty());

    starhaven::data::RandomItemTable empty_random;
    starhaven::data::StandardBonusTable any_std;
    starhaven::data::SpecialBonusTable any_sp;
    StarterGenerationTables bad_gen{empty_random, any_std, any_sp};
    CHECK_FALSE(start_campaign(draft, true, full_items, bad_gen, cache, out, true));
    CHECK(out.map_file == "sentinel");

    const auto unready = starting_draft(seat_words(), false);
    REQUIRE_FALSE(unready.ready());
    CHECK_FALSE(start_campaign(unready, true, full_items, gen.tables(), cache, out, true));
    CHECK(out.map_file == "sentinel");
}

TEST_CASE("Custom route matches the live native custom-party inventory order", "[new_game]") {
    // Skill sets produced in a live native MM6 1.2 Create Party run (Sikarugir
    // Wine witness in research 0081): native item sequences per seat were
    // [ring, 58, 1, 15, 84, 345, 505], [ring, 58, 1, 15, 47, 312],
    // [ring, 58, 61, 50, 84, 367], [ring, 58, 61, 15, 66, 301].
    const auto items = synthetic_items();
    const auto gen = make_test_generation();
    assets::AssetCache cache;
    auto draft = starting_draft(seat_words(), false);
    const std::array<std::array<int, 2>, 4> electives{{
        {{skill_id("Dagger"), skill_id("Shield")}},
        {{skill_id("Sword"), skill_id("Dagger")}},
        {{skill_id("Staff"), skill_id("Shield")}},
        {{skill_id("Staff"), skill_id("Leather")}},
    }};
    for (std::size_t m = 0; m < 4; ++m)
        for (int s : electives[m])
            REQUIRE(draft.toggle_skill(m, s));
    for (std::size_t pass = 0; pass < 12 && draft.remaining() > 0; ++pass)
        for (std::size_t m = 0; m < 4 && draft.remaining() > 0; ++m)
            for (std::size_t a = 0; a < kAttributeCount && draft.remaining() > 0; ++a)
                while (draft.remaining() > 0 && draft.adjust(m, a, 1)) {
                }
    REQUIRE(draft.remaining() == 0);
    REQUIRE(draft.ready());

    SaveState state;
    REQUIRE(start_campaign(draft, true, items, gen.tables(), cache, state, false, 99));
    const std::array<std::vector<int>, 4> expected_after_ring{{
        {1, 15, 84, 345, 505},
        {1, 15, 47, 312},
        {61, 50, 84, 367},
        {61, 15, 66, 301},
    }};
    for (std::size_t m = 0; m < 4; ++m) {
        CHECK(state.party[m].equipped[static_cast<std::size_t>(Slot::Weapon)] == 58);
        CHECK(pack_has_one_starter_ring(state.packs[m]));
        std::vector<int> ids;
        for (std::size_t i = 1; i < state.packs[m].size(); ++i)
            ids.push_back(state.packs[m][i].item_id);
        CHECK(ids == expected_after_ring[m]);
    }
    CHECK(state.party[0].known_spells == std::set<int>{45});
    CHECK(state.party[1].known_spells == std::set<int>{12});
    CHECK(state.party[2].known_spells == std::set<int>{67});
    CHECK(state.party[3].known_spells == std::set<int>{1});
}
