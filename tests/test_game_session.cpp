#include "game/game_session.hpp"

#include "game/equipment.hpp"
#include "game/interiors.hpp"
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cmath>
#include <utility>

using namespace starhaven;
using namespace starhaven::game;

namespace {
world::MapSession destination(std::string name) {
    world::MapSession map;
    map.file_name = std::move(name);
    map.kind = world::MapKind::Indoor;
    map.refill_days = 7;
    map.objects.push_back({1, "First", 1, {}, 0});
    map.objects.push_back({2, "Second", 2, {}, 1});
    return map;
}
}  // namespace

TEST_CASE("ten real seconds produce the same movement and clock at different frame rates",
          "[session]") {
    for (const int fps : {30, 60, 120, 144}) {
        CAPTURE(fps);
        GameSession live;
        live.clock = GameClock{0};
        live.camera.position = {};
        FixedSteps steps;
        MoveInput input;
        input.forward = true;
        input.dt = FixedSteps::kStep;
        const data::MonsterStatsTable monsters;
        const data::SpellStatsTable spells;
        int ticks = 0;
        for (int frame = 0; frame <= 10 * fps; ++frame) {
            const auto time = FixedSteps::Clock::time_point{} +
                              std::chrono::duration_cast<FixedSteps::Clock::duration>(
                                  std::chrono::nanoseconds{1000000000LL * frame / fps});
            const int count = steps.advance(time, true, false);
            ticks += count;
            for (int i = 0; i < count; ++i)
                (void)live.advance(input, true, monsters, spells);
        }
        REQUIRE(ticks == 600);
        REQUIRE(live.clock.minutes() == 5);
        REQUIRE(std::abs(std::hypot(live.camera.position.x, live.camera.position.z) - 4000) < 0.1);
    }
}

TEST_CASE("pauses discard wall time and deterministic frames advance exactly once", "[session]") {
    using namespace std::chrono_literals;
    FixedSteps steps;
    const auto t = FixedSteps::Clock::time_point{};
    REQUIRE(steps.advance(t, true, false) == 0);
    REQUIRE(steps.advance(t + 2s, true, false) == 15);
    REQUIRE(steps.advance(t + 3s, false, false) == 0);
    REQUIRE(steps.advance(t + 10s, true, false) == 0);
    REQUIRE(steps.advance(t + 10s, true, true) == 1);
    REQUIRE(steps.advance(t + 10s, false, true) == 0);
    GameSession live;
    live.turn_based = true;
    live.pending_round = true;
    REQUIRE(live.advance({}, true, {}, {}).elapsed == 1);
    REQUIRE(live.advance({}, true, {}, {}).elapsed == 0);
    REQUIRE(live.hourglass_turn == 1);
}

TEST_CASE("defeat in a town region cannot leave the party on the battlefield", "[session]") {
    GameSession live;
    live.session.file_name = "OutB3.Odm";
    CHECK(live.defeat_destination() == kNewGameMap);
    live.visited_towns = {"OutD3.Odm"};
    CHECK(live.defeat_destination() == "OutD3.Odm");
    live.visited_towns.emplace_back("outb3.odm");
    CHECK(live.defeat_destination() == kNewGameMap);
    CHECK(live.visited_towns.size() == 2);
}

TEST_CASE("a long weapon recovery cannot stall the next turn", "[session]") {
    GameSession live;
    live.turn_based = true;
    live.party_recovery = recovery_seconds(100);
    live.pending_round = true;
    REQUIRE(live.advance({}, true, {}, {}).elapsed == 1);
    REQUIRE(live.party_recovery > 0);
    REQUIRE(live.advance({}, true, {}, {}).elapsed == 0);
    REQUIRE_FALSE(live.prepare_strike());
    REQUIRE_FALSE(live.wait_turn());
    CHECK(live.striker == 0);
    REQUIRE(live.advance({}, true, {}, {}).elapsed == 1);
    CHECK(live.party_recovery == 0);
    CHECK(live.hourglass_turn == 2);
    CHECK(live.prepare_strike());
    CHECK_FALSE(live.pending_round);
    REQUIRE(live.wait_turn());
    CHECK_FALSE(live.prepare_strike());
    REQUIRE(live.advance({}, true, {}, {}).elapsed == 1);
    CHECK(live.hourglass_turn == 3);
    CHECK(live.advance({}, true, {}, {}).elapsed == 0);
}

TEST_CASE("real-time attacks respect cooldowns without spending turns", "[session]") {
    GameSession live;
    live.party_recovery = 0.25f;
    CHECK_FALSE(live.wait_turn());
    CHECK_FALSE(live.prepare_strike());
    CHECK_FALSE(live.pending_round);
    MoveInput input;
    input.dt = 0.25f;
    REQUIRE(live.advance(input, true, {}, {}).elapsed == 0.25f);
    CHECK(live.prepare_strike());
    CHECK(live.hourglass_turn == 0);
}

TEST_CASE("equipment swaps keep the old item and stats intact on failure", "[session]") {
    Pack pack;
    Character who;
    who.equipped[0] = 9;
    who.worn_special[0] = 7;
    who.equipped_broken[0] = true;
    who.max_hit_points = who.hit_points = 50;
    EnchantPower old;
    old.hit_points = 5;
    for (int i = 0; i < kPackWidth * kPackHeight; ++i)
        REQUIRE(pack.add(1, 1, 1));
    REQUIRE_FALSE(equip(who, pack, Slot::Weapon, 0, 0, 2, 2, old, {}));
    REQUIRE(who.equipped[0] == 9);
    REQUIRE(who.hit_points == 50);
    REQUIRE(pack.size() == static_cast<std::size_t>(kPackWidth) * kPackHeight);
    pack.remove(1, 0);
    pack.remove(1, 1);
    pack.remove(0, 1);
    REQUIRE(equip(who, pack, Slot::Weapon, 0, 0, 2, 2, old, {}));
    REQUIRE(who.hit_points == 45);
    REQUIRE_FALSE(who.equipped_broken[0]);
    REQUIRE(pack.at(0, 0)->item_id == 9);
    REQUIRE(pack.at(0, 0)->broken);
    REQUIRE(pack.at(0, 0)->special_bonus == 7);
    REQUIRE(equip(who, pack, Slot::Weapon, 0, 0, 1, 1, {}, old, 12));
    REQUIRE(who.worn_charges[0] == 0);
    REQUIRE(who.equipped_broken[0]);
}

TEST_CASE("a failed destination preserves the departure, gold, time and world memory",
          "[session]") {
    GameSession live;
    assets::AssetCache cache;
    live.session = destination("A.blv");
    live.gold = 50;
    live.clock = GameClock{0};
    live.map_memory["b.blv"].progress.summons.push_back({42, {}});
    REQUIRE_FALSE(live.enter_map(destination("B.blv"), {}, {}, cache, nullptr, {20, 2}));
    REQUIRE(live.gold == 50);
    REQUIRE(live.clock.day() == 0);
    REQUIRE(live.session.file_name == "A.blv");
    REQUIRE_FALSE(live.map_memory.contains("a.blv"));
    live.map_memory.clear();
    live.session.progress.collected.insert(0);
    REQUIRE(live.enter_map(destination("B.blv"), {}, {}, cache, nullptr, {20, 2}));
    REQUIRE(live.gold == 30);
    REQUIRE(live.clock.day() == 2);
    REQUIRE(live.map_memory.at("a.blv").remembered_day == 0);
    REQUIRE(live.enter_map(destination("a.blv"), {}, {}, cache));
    REQUIRE(live.session.objects.size() == 1);
    REQUIRE(live.session.objects.front().source_index == 1);
    REQUIRE(live.enter_map(destination("B.blv"), {}, {}, cache));
    REQUIRE(live.enter_map(destination("A.blv"), {}, {}, cache, nullptr, {0, 7}));
    REQUIRE(live.session.objects.size() == 2);
}

TEST_CASE("earlier snapshot restores campaign counters and reanchors hourly effects", "[session]") {
    GameSession live;
    live.session = destination("A.blv");
    live.session.progress.next_refill = 6;
    live.session.progress.collected.insert(1);
    live.clock = GameClock{4LL * kMinutesPerDay};
    live.initialize_timers();
    live.bounty_month_paid = 0;
    live.kills_this_month.insert(5);
    live.portal_used_day = 4;
    live.hours_awake = 3;
    live.party[0].hit_points = 20;
    live.party[0].poisoned = 2;
    live.party[0].derived_bonus[2] = 6;
    live.script_state.timers[2] = 71;
    live.script_state.character_bits.insert(3);
    live.script_state.luck = 1234;
    live.greeted_npcs.insert(1);
    REQUIRE(live.packs[0].add(1, 1, 1, true, 0, 0, 0, 0, true, true));
    SaveState restored;
    REQUIRE(parse_save(save_text(live.snapshot()), restored));
    live.clock.advance_hours(40 * kHoursPerDay);
    live.update_month();
    REQUIRE(live.kills_this_month.empty());
    live.initialize_timers();
    assets::AssetCache cache;
    auto memories = load_map_memories(restored.remembered);
    REQUIRE(live.enter_map(destination("A.blv"), {}, {}, cache, &memories));
    live.apply_party(restored, {});
    REQUIRE(live.session.objects.size() == 1);
    REQUIRE(live.session.objects.front().source_index == 0);
    REQUIRE(live.session.progress.next_refill == 6);
    REQUIRE(live.kills_this_month.contains(5));
    REQUIRE(live.bounty_month_paid == 0);
    REQUIRE(live.portal_used_day == 4);
    REQUIRE(live.hours_awake == 3);
    REQUIRE(live.party[0].derived_bonus[2] == 6);
    REQUIRE(live.script_state.timers[2] == 71);
    REQUIRE(live.script_state.character_bits.contains(3));
    REQUIRE(live.script_state.luck == 1234);
    REQUIRE(live.greeted_npcs.contains(1));
    REQUIRE(live.packs[0].at(0, 0)->broken);
    live.tick_conditions();
    REQUIRE(live.party[0].hit_points == 20);
    live.clock.advance_hours(1);
    live.tick_conditions();
    REQUIRE(live.party[0].hit_points == 18);
}

TEST_CASE("population seed, summons and arena rank survive serialization", "[session]") {
    GameSession live;
    live.session = destination("ZArena.blv");
    auto& progress = live.session.progress;
    progress.population_seed = 0xffffffffU;
    progress.summons.push_back({22, {1, 2, 3}});
    progress.arena_rank = 2;
    SaveState restored;
    REQUIRE(parse_save(save_text(live.snapshot()), restored));
    auto memories = load_map_memories(restored.remembered);
    const auto& saved = memories.at("zarena.blv").progress;
    REQUIRE(saved.population_seed == progress.population_seed);
    REQUIRE(saved.summons.size() == 1);
    REQUIRE(saved.summons[0].position.z == 3);
    REQUIRE(saved.arena_rank == 2);
}

TEST_CASE("rewards settle once without any HUD interaction", "[session]") {
    GameSession live;
    live.session = destination("ZArena.blv");
    live.session.progress.arena_rank = 1;
    for (int id = 79; id <= 93; ++id)
        live.script_state.autonotes.insert(id);
    const int start = live.gold;
    REQUIRE_FALSE(live.settle_rewards().empty());
    REQUIRE(live.script_state.awards.contains(62));
    REQUIRE(live.script_state.awards.contains(85));
    REQUIRE(live.gold == start + 500);
    REQUIRE(live.settle_rewards().empty());
    REQUIRE(live.gold == start + 500);
}

TEST_CASE("version eight map records default to the installed population", "[session]") {
    SaveState state;
    state.map_file = "A.blv";
    auto text = save_text(state);
    text.replace(0, text.find('\n'), "starhaven-save\t8");
    text.erase(text.find("campaign\t"), text.find("character\t") - text.find("campaign\t"));
    text.insert(text.find("end\n"), "recall\tA.blv\t2\t0\t0\t1\t5\t1\t0\t0\n");
    SaveState restored;
    REQUIRE(parse_save(text, restored));
    REQUIRE(restored.remembered.size() == 1);
    REQUIRE_FALSE(restored.remembered.front().progress.population_seed);
    REQUIRE(restored.remembered.front().progress.next_refill == -1);
    REQUIRE(restored.remembered.front().dead.front() == 5);
}

TEST_CASE("daily services, wages and map refill settle only once when due", "[session]") {
    GameSession live;
    live.session = destination("A.blv");
    live.initialize_timers();
    live.gold = 20;
    live.party_food = 0;
    auto& hire = live.hirelings.emplace_back();
    hire.weekly_cost = 7;
    hire.benefit.food_per_day = 1;
    hire.benefit.food_cap = 5;
    assets::AssetCache cache;
    REQUIRE_FALSE(live.refill_if_due({}, cache));
    live.clock.advance_hours(7 * kHoursPerDay);
    REQUIRE(live.refill_if_due({}, cache));
    REQUIRE_FALSE(live.refill_if_due({}, cache));
    REQUIRE(live.session.progress.next_refill == 14);
    REQUIRE_FALSE(live.update_hirelings().empty());
    REQUIRE(live.update_hirelings().empty());
    REQUIRE(live.party_food == 1);
    REQUIRE(live.gold == 13);
    REQUIRE(live.next_wage_day == 14);
}

TEST_CASE("the stable survey counts distinct visits after accepting the job", "[session]") {
    GameSession live;
    live.session = destination("A.blv");
    REQUIRE(live.survey_stable(48) == 0);
    live.script_state.bits.insert(116);
    REQUIRE(live.survey_stable(47) == 0);
    REQUIRE(live.survey_stable(49) == 1);
    REQUIRE(live.survey_stable(49) == 1);
    for (int id = 50; id <= 56; ++id)
        REQUIRE(live.survey_stable(id) == id - 48);
    REQUIRE_FALSE(live.script_state.bits.contains(117));
    SaveState saved;
    REQUIRE(parse_save(save_text(live.snapshot()), saved));
    GameSession restored;
    restored.apply_party(saved, {});
    REQUIRE(restored.survey_stable(48) == 9);
    REQUIRE(restored.script_state.bits.contains(117));
    restored.script_state.awards.insert(6);
    REQUIRE(restored.survey_stable(48) == 0);
}

TEST_CASE("library audience and the ending depend on earned progress", "[session]") {
    GameSession live;
    REQUIRE(live.audience(168) == 168);
    REQUIRE(live.audience(553) == 168);
    REQUIRE_FALSE(live.script_state.awards.contains(35));
    REQUIRE(live.packs[0].add(461, 1, 1));
    REQUIRE(live.audience(168) == 553);
    REQUIRE(live.script_state.awards.contains(35));
    live.script_state.bits.insert(177);
    REQUIRE(live.audience(168) == 554);
    live.credit_kill(173);
    REQUIRE_FALSE(live.script_state.bits.contains(202));
    live.credit_kill(172);
    REQUIRE(live.script_state.bits.contains(202));
    REQUIRE_FALSE(live.won());
    live.script_state.bits.insert(237);
    REQUIRE_FALSE(live.won());
    live.script_state.awards.insert(36);
    REQUIRE(live.won());
}

TEST_CASE("dungeon switches survive revisits separately and expire on refill", "[session]") {
    GameSession live;
    assets::AssetCache cache;
    const auto loaded = [](int id) {
        auto map = destination(id == 1 ? "A.blv" : "B.blv");
        map.map_id = id;
        return map;
    };
    live.session = loaded(1);
    auto& vars = live.script_state.variables;
    vars[154] = 3;
    vars[239] = 7;
    REQUIRE(live.enter_map(loaded(2), {}, {}, cache));
    REQUIRE_FALSE(vars.contains(154));
    vars[154] = 1;
    REQUIRE(live.enter_map(loaded(1), {}, {}, cache));
    REQUIRE(vars.at(154) == 3);
    REQUIRE(live.enter_map(loaded(2), {}, {}, cache));
    REQUIRE(vars.at(154) == 1);
    REQUIRE(live.enter_map(loaded(1), {}, {}, cache, nullptr, {0, 7}));
    REQUIRE_FALSE(vars.contains(154));
    REQUIRE(vars.at(239) == 7);
}

TEST_CASE("an indoor floor below zero supports the walking party", "[session]") {
    GameSession live;
    live.session = destination("Below.blv");
    const std::array<render::Vec3, 4> quad = {
        {
            {-512, -900, -512},
            {512, -900, -512},
            {512, -900, 512},
            {-512, -900, 512},
        },
    };
    live.session.collision.add_polygon(quad, {0, 1, 0});
    live.camera.position = {0, -700 + kEyeHeight, 0};
    MoveInput input;
    input.dt = 1.0f / 60;
    input.forward = true;
    input.speed = 80;
    for (int i = 0; i < 60; ++i)
        (void)live.advance(input, false, {}, {});
    REQUIRE(live.camera.position.y == -900 + kEyeHeight);
    REQUIRE(std::abs(live.camera.position.z) > 70);
    REQUIRE(live.fall_speed == 0);
}

TEST_CASE("outdoor arrivals use an authored platform or a dry fallback", "[session]") {
    GameSession live;
    live.session.kind = world::MapKind::Outdoor;
    live.session.terrain.heightmap.fill(2);
    live.session.terrain.tilemap.fill(1);
    live.session.water_tile[1] = true;
    live.session.terrain.tilemap[64 * 128 + 65] = 0;
    live.arrive_at_start();
    REQUIRE(live.camera.position.x == 768);
    REQUIRE(live.camera.position.z == -256);
    REQUIRE(live.camera.position.y == 64 + kEyeHeight);
    live.session.decorations.push_back({"Party Start", {100, 180, 200}});
    live.arrive_at_start();
    REQUIRE(live.camera.position.x == 100);
    REQUIRE(live.camera.position.y == 180 + kEyeHeight);
    REQUIRE(live.camera.position.z == 200);
}

TEST_CASE("unequipping is atomic and keeps a broken spent wand spent", "[session]") {
    Pack pack;
    Character who;
    who.equipped[0] = 7;
    who.worn_standard[0] = 2;
    who.worn_strength[0] = 3;
    who.worn_special[0] = 5;
    who.equipped_broken[0] = true;
    who.hit_points = who.max_hit_points = 50;
    who.spell_points = who.max_spell_points = 22;
    EnchantPower bonus;
    bonus.hit_points = 4;
    bonus.spell_points = 2;
    REQUIRE(pack.add(1, kPackWidth, kPackHeight));
    REQUIRE_FALSE(unequip(who, pack, Slot::Weapon, 1, 2, bonus));
    CHECK(who.equipped[0] == 7);
    CHECK(who.hit_points == 50);
    CHECK(who.spell_points == 22);
    REQUIRE(pack.remove(0, 0) == 1);
    REQUIRE(unequip(who, pack, Slot::Weapon, 1, 2, bonus));
    CHECK(who.hit_points == 46);
    CHECK(who.spell_points == 20);
    CHECK(who.equipped[0] == 0);
    REQUIRE(pack.at(0, 1) != nullptr);
    CHECK(pack.at(0, 1)->standard_strength == 3);
    CHECK(pack.at(0, 1)->special_bonus == 5);
    CHECK(pack.at(0, 1)->broken);
    CHECK(pack.at(0, 1)->charges_initialized);
    REQUIRE(equip(who, pack, Slot::Weapon, 0, 1, 1, 1, {}, bonus, 12));
    CHECK(who.worn_charges[0] == 0);
    CHECK(who.max_hit_points == 50);
}

TEST_CASE("a fast walk stops at a trunk, slides along it and can leave an overlapping save",
          "[session]") {
    GameSession live;
    live.session.kind = world::MapKind::Outdoor;
    live.session.decorations.push_back({"tree", {0, 0, -250}, 0, 96});
    live.camera.position = {0, kEyeHeight, 0};
    live.camera.yaw = 0;
    MoveInput input;
    input.forward = true;
    input.speed = 30000;
    const auto walk = [&] { (void)live.advance(input, false, {}, {}); };
    walk();
    REQUIRE(std::abs(live.camera.position.z + 90) < 0.01f);
    input.speed = 400;
    input.right = true;
    walk();
    // A right strafe follows the camera basis even when facing south.
    REQUIRE(live.camera.position.x * live.camera.right().x > 0);
    REQUIRE(flat_squared(live.camera.position, live.session.decorations[0].position) >= 159 * 159);
    live.camera.position = {0, kEyeHeight, -200};
    input.right = false;
    input.forward = false;
    walk();
    REQUIRE(live.camera.position.z == -200);
    input.back = true;
    walk();
    REQUIRE(live.camera.position.z > -200);
    live.session.decorations[0].descriptor_flags = 1;
    input.back = false;
    input.forward = true;
    input.speed = 30000;
    walk();
    REQUIRE(live.camera.position.z < -500);
}

TEST_CASE("decorations above and below the party leave the path clear", "[session]") {
    GameSession live;
    live.session.kind = world::MapKind::Indoor;
    live.session.decorations.push_back({"tree", {0, 300, -250}, 0, 96});
    live.session.decorations.push_back({"tree", {0, -300, -250}, 0, 96});
    live.camera.position = {0, kEyeHeight, 0};
    live.camera.yaw = 0;
    MoveInput input;
    input.forward = true;
    input.speed = 30000;
    (void)live.advance(input, false, {}, {});
    REQUIRE(live.camera.position.z < -490);
}

TEST_CASE("both maps use only active Wizard Eye benefits", "[session]") {
    GameSession live;
    live.eye_rank = 2;
    REQUIRE(live.map_eye_rank() == -1);
    live.hirelings.emplace_back().benefit.wizard_eye = true;
    REQUIRE(live.map_eye_rank() == 1);
    live.eye_until = live.clock.minutes() + 1;
    REQUIRE(live.map_eye_rank() == 2);
    live.hirelings.clear();
    live.eye_rank = 0;
    REQUIRE(live.map_eye_rank() == 0);
    live.clock.advance_minutes(1);
    REQUIRE(live.map_eye_rank() == -1);
}

TEST_CASE("an opened chest cannot fire its trap again", "[session]") {
    GameSession live;
    live.session.chest_flags = {0, 1};
    live.session.lock_difficulty = 10;
    for (auto& member : live.party) {
        member.hit_points = 200;
    }
    REQUIRE(live.resolve_trap(0).message.empty());
    REQUIRE(live.resolve_trap(-1).message.empty());
    REQUIRE_FALSE(live.resolve_trap(1).message.empty());
    const int remaining = live.party.front().hit_points;
    REQUIRE(remaining < 200);
    live.opened_chests.insert(1);
    REQUIRE(live.resolve_trap(1).message.empty());
    REQUIRE(live.party.front().hit_points == remaining);
}

TEST_CASE("a missed target costs no strike or turn", "[session]") {
    GameSession live;
    live.turn_based = true;
    REQUIRE(live.prepare_strike());
    const auto result = live.strike({}, {}, {}, {}, {}, {});
    REQUIRE_FALSE(result.member.has_value());
    REQUIRE_FALSE(live.pending_round);
    REQUIRE(live.party_recovery == 0);
    REQUIRE(live.striker == 0);
}

TEST_CASE("turn mode prevents walking even while a round advances", "[session]") {
    GameSession live;
    live.camera.position = {10, 45, 20};
    live.turn_based = true;
    live.pending_round = true;
    MoveInput input;
    input.forward = true;
    input.up = true;
    REQUIRE(live.advance(input, true, {}, {}).elapsed == 1);
    CHECK(live.camera.position.x == 10);
    CHECK(live.camera.position.y == 45);
    CHECK(live.camera.position.z == 20);
}

TEST_CASE("a defeat costs one week and resting after rescue consumes food", "[session]") {
    GameSession live;
    live.party_food = kRestFoodCost;
    for (auto& member : live.party) {
        member.hit_points = 0;
        member.max_hit_points = 20;
    }
    const auto day = live.clock.day();
    REQUIRE(live.recover_from_defeat());
    REQUIRE_FALSE(live.recover_from_defeat());
    REQUIRE(live.clock.day() == day + 7);
    REQUIRE(live.reputation == -10);
    REQUIRE(live.party.front().hit_points == 1);
    live.pending_round = true;
    live.party_recovery = 5;
    live.arrive_at_refuge();
    REQUIRE_FALSE(live.pending_round);
    REQUIRE(live.party_recovery == 0);
    REQUIRE(live.camp() == RestResult::Rested);
    REQUIRE(live.party_food == 0);
    REQUIRE(live.party.front().hit_points == 20);
}

TEST_CASE("room picture indices keep the video, panel and innkeeper together", "[session]") {
    CHECK(interior_video(25) == "tavrich");
    CHECK(interior_panel(25) == 15);
    CHECK(proprietor_picture(25) == 530);
    CHECK(interior_panel(1) == 22);
    CHECK(proprietor_picture(1) == 505);
    CHECK(interior_panel(118) == 55);
    CHECK(proprietor_picture(118) == 0);
    CHECK(proprietor_picture(0) == 0);
    CHECK(interior_panel(119) == 0);
}

TEST_CASE("the inn charges only for a service delivered and supplies its own food", "[session]") {
    GameSession live;
    data::BuildingStatsEntry inn;
    inn.type = "Tavern";
    inn.price_factor = 6;
    CHECK_FALSE(sells_goods(inn));
    data::BuildingStatsEntry temple;
    temple.type = "Temple";
    CHECK_FALSE(sells_goods(temple));
    data::BuildingStatsEntry merchant;
    merchant.type = "Weapon Shop";
    CHECK(sells_goods(merchant));
    data::NpcNewsTable news;
    live.gold = 5;
    live.party_food = 0;
    auto& guest = live.party.front();
    guest.hit_points = 3;
    guest.max_hit_points = 20;
    const auto start = live.clock.minutes();
    REQUIRE_FALSE(live.tavern_service(inn, 0, news).empty());
    CHECK(live.gold == 5);
    CHECK(live.clock.minutes() == start);
    REQUIRE_FALSE(live.tavern_service(inn, 3, news).empty());
    CHECK(live.gold == 5);
    live.gold = 10;
    REQUIRE_FALSE(live.tavern_service(inn, 2, news).empty());
    CHECK(guest.affliction == "Drunk");
    REQUIRE_FALSE(live.tavern_service(inn, 0, news).empty());
    CHECK(guest.affliction.empty());
    CHECK(guest.hit_points == 20);
    CHECK(live.clock.minutes() == start + 8 * 60);
    CHECK(live.gold == 3);
    CHECK(live.party_food == 0);
    REQUIRE_FALSE(live.tavern_service(inn, 1, news).empty());
    CHECK(live.gold == 0);
    CHECK(live.party_food == 1);
    CHECK(live.tavern_service(inn, 4, news).empty());
}

TEST_CASE("learned light and eye effects keep their duration through a reload", "[session]") {
    GameSession live;
    live.clock = GameClock{540};
    REQUIRE_FALSE(live.apply_sight_spell(2, 1, 0));
    REQUIRE_FALSE(live.apply_sight_spell(1, 0, 0));
    CHECK(live.torch_until == 0);
    REQUIRE(live.apply_sight_spell(1, 1, 0));
    REQUIRE(live.apply_sight_spell(12, 2, 2));
    CHECK(live.torch_until == 600);
    CHECK(live.eye_until == 660);
    const auto saved = live.snapshot();
    GameSession restored;
    restored.apply_party(saved, {});
    CHECK(restored.torch_until == 600);
    CHECK(restored.map_eye_rank() == 2);
    restored.clock.advance_minutes(120);
    CHECK(restored.map_eye_rank() == -1);
    REQUIRE(restored.apply_sight_spell(12, 1, 0));
    CHECK(restored.map_eye_rank() == 0);
}
