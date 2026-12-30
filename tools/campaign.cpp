// Install-backed campaign regression. Choose targets and issue commands,
// without injecting inventory, journal entries or quest bits.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "campaign_route.hpp"
#include "core/data/game_data.hpp"
#include "core/lod/lod_archive.hpp"
#include "core/platform/paths.hpp"
#include "game/completion.hpp"
#include "game/conversation.hpp"
#include "game/equipment.hpp"
#include "game/game_session.hpp"
#include "game/inspect.hpp"
#include "game/new_game.hpp"
#include "game/training.hpp"
#include "game/travel.hpp"

namespace {
using namespace starhaven;
using namespace starhaven::game;

void check(bool ok, const std::string& reason) {
    if (!ok)
        throw std::runtime_error(reason);
}

enum class Run : std::uint8_t { Main, SideQuests, Opening, Walk };

Run mode(int argc, const char* const* argv) {
    if (argc == 1)
        return Run::Main;
    if (argc == 2) {
        const std::string_view argument(argv[1]);
        if (argument == "--side")
            return Run::SideQuests;
        if (argument == "--opening")
            return Run::Opening;
        if (argument == "--walk")
            return Run::Walk;
    }
    throw std::runtime_error("usage: campaign [--side|--opening|--walk]");
}

struct Campaign {
    std::filesystem::path dir;
    assets::AssetCache cache;
    data::MonsterStatsTable monsters;
    data::MapStatsTable maps;
    data::ItemStatsTable items;
    data::RandomItemTable random;
    data::StandardBonusTable standard;
    data::SpecialBonusTable special;
    data::NpcDialogueTable dialogue;
    world::MapScript global;
    GameSession live;
    int room = 0;
    int events = 0;
    int transfers = 0;
    bool walking = false;
    int steps = 0;
    data::SpellStatsTable spells;
    data::DescriptionTable skills;

    void alive() const {
        check(std::ranges::any_of(live.party, [](const auto& member) { return member.can_act(); }),
              "party incapacitated on " + live.session.file_name);
    }

    void walk_to(std::span<const campaign::Target> targets) {
        alive();
        steps += campaign::approach(live, targets, monsters, spells);
    }

    void load(const std::string& file, MapMemories* memories = nullptr, TravelCost cost = {}) {
        world::MapSession next;
        check(world::load_map_session(dir / "Games.lod", dir, file, cache, next) ==
                  world::MapSessionError::None,
              "load " + file);
        check(live.enter_map(std::move(next), monsters, items, cache, memories, cost),
              "enter " + file);
        live.arrive_at_start();
        room = 0;
        if (memories == nullptr)
            ++transfers;
    }

    void restore(const SaveState& state) {
        auto memories = load_map_memories(state.remembered);
        live = GameSession{};
        load(state.map_file, &memories);
        live.apply_party(state, {});
    }

    void checkpoint() {
        const auto text = save_text(live.snapshot());
        SaveState saved;
        check(parse_save(text, saved) && save_text(saved) == text, "save round trip");
        restore(saved);
        std::cout << "Reloaded " << saved.map_file << " after " << events << " events\n";
    }

    void start() {
        const auto install = platform::install_from_env();
        if (!install)
            throw std::runtime_error("Set STARHAVEN_GAME_DIR to the game installation");
        dir = *install / "data";
        cache.open(dir);
        data::InterfaceStrings words;
        data::TextTable table;
        constexpr auto kLoaded = data::GameDataError::None;
        check(data::load_map_stats(dir, maps) == kLoaded &&
                  data::load_item_stats(dir, items) == kLoaded &&
                  data::load_text_table(dir, "MONSTERS.TXT", table) == kLoaded &&
                  data::load_interface_strings(dir, words) == kLoaded &&
                  data::load_random_items(dir, random) == kLoaded &&
                  data::load_standard_bonuses(dir, standard) == kLoaded &&
                  data::load_special_bonuses(dir, special) == kLoaded &&
                  data::load_npc_dialogue(dir, dialogue) == kLoaded,
              "load campaign tables");
        (void)data::MonsterStatsTable::parse(table, monsters);
        lod::LodArchive icons;
        std::span<const std::byte> raw;
        check(lod::LodArchive::open(dir / "icons.lod", icons) == lod::LodError::None &&
                  icons.payload("GLOBAL.EVT", raw) == lod::LodArchive::PayloadError::None &&
                  world::MapScript::parse(raw, global) == world::MapScriptError::None,
              "load global events");
        SaveState fresh;
        check(start_campaign(starting_draft(words), true, items,
                             StarterGenerationTables{random, standard, special}, cache, fresh,
                             true),
              "new game");
        restore(fresh);
        const auto opening = live.camera.position;
        live.arrive_at_start();
        check(render::length(live.camera.position - opening) < 1.0f,
              "arrival disagrees with new game");
    }

    void go(std::string_view code) {
        auto distance = [&](const std::string& file) {
            const auto here = data::map_code_of(file);
            check(here.size() == 2, "expected outdoor map, got " + file);
            return std::abs(here[0] - code[0]) + std::abs(here[1] - code[1]);
        };
        while (const int left = distance(live.session.file_name)) {
            const auto routes = overland_routes(live.session.file_name, maps);
            const auto it = std::ranges::find_if(
                routes, [&](const auto& route) { return distance(route.map_file) < left; });
            check(it != routes.end(), "no route to " + std::string(code));
            load(it->map_file, nullptr, {0, it->days});
        }
    }

    void deliver() {
        std::erase_if(live.script_item_state.pending, [&](const auto& item) {
            const auto* row = items.at(static_cast<std::size_t>(item.item_id));
            check(row != nullptr, "unknown item");
            const auto& icon = cache.icon(row->picture);
            return deliver_script_item(item, std::max(1, cells_across(icon.width())),
                                       std::max(1, cells_across(icon.height())), live.packs);
        });
    }

    // Look for a supported spot within reach. This tests picking and
    // floor geometry independently of the path between the two spots.
    bool aim_at(std::uint16_t id, render::Vec3 target) {
        const auto& map = live.session;
        for (const float radius : {160.f, 288.f, 400.f, 80.f}) {
            for (int i = 0; i < 16; ++i) {
                const float angle = static_cast<float>(i) * render::kPi / 8;
                const float x = target.x + radius * std::cos(angle);
                const float z = target.z + radius * std::sin(angle);
                float y = 0;
                const bool floor = map.collision.floor_below({x, target.y + kStepHeight, z}, y);
                if (map.outdoor()) {
                    const float terrain = map.terrain_height_at(x, z);
                    y = floor ? std::max(y, terrain) : terrain;
                } else if (!floor) {
                    continue;
                }
                const render::Vec3 eye{x, y + kEyeHeight, z};
                const auto delta = target - eye;
                const float pitch = std::atan2(delta.y, radius);
                if (std::abs(pitch) > render::Camera::kMaxPitch)
                    continue;
                const auto forward = render::normalize(delta);
                const auto face = aimed_face(map, eye, forward);
                const auto decor = aimed_decoration(map, eye, forward);
                if (decor && (!face.found() || decor->distance < face.distance)) {
                    if (decor->event != id || decor->global)
                        continue;
                } else if (face.event_id != id) {
                    continue;
                }
                live.camera.position = eye;
                live.camera.pitch = pitch;
                live.camera.yaw = std::atan2(delta.x, -delta.z);
                return true;
            }
        }
        return false;
    }

    bool target_event(std::uint16_t id) {
        if (live.council_event(room) == id)
            return true;
        const auto& map = live.session;
        std::vector<campaign::Target> targets;
        bool found = false;
        visit_event_faces(map, [&](std::uint16_t event, std::size_t, render::Vec3 centre) {
            if (!found && event == id) {
                if (walking)
                    targets.push_back({centre, id});
                else
                    found = aim_at(id, centre);
            }
        });
        if (found)
            return true;
        for (const auto& d : map.decorations) {
            if (!d.visible() || d.event_id != id)
                continue;
            auto centre = d.position;
            const auto* type = map.decoration_types.at(d.descriptor_id);
            centre.y += type == nullptr ? 32.f : static_cast<float>(type->height) * 0.5f;
            if (walking)
                targets.push_back({centre, id});
            else if (aim_at(id, centre))
                return true;
        }
        if (!targets.empty()) {
            walk_to(targets);
            std::cout << map.file_name << " reached event " << id << " at step " << steps << '\n';
            return true;
        }
        return false;
    }

    void enter(int building) {
        room = building;
        if (room == 600 || room == 601)
            return;
        for (const auto& b : live.session.buildings)
            if (b.building_id == room) {
                for (int i = 0; i < 24 && !live.clock.open(b.opens, b.closes); ++i)
                    live.clock.advance_hours(1);
                check(live.clock.open(b.opens, b.closes), "closed");
                (void)live.survey_stable(room);
                return;
            }
        throw std::runtime_error("missing building " + std::to_string(room));
    }

    void run(std::uint16_t id, bool npc = false) {
        const auto label =
            live.session.file_name + (npc ? " topic " : " event ") + std::to_string(id);
        if (!npc)
            check(target_event(id), label + " unavailable");
        ScriptContinuation request{
            live.session.file_name, id, -1, npc, npc, {},
        };
        ++events;
        for (int i = 0; i < 32; ++i) {
            auto out = live.interact(global, request, -1, items);
            check(out.ran && out.unsupported.empty(), label + " failed");
            (void)apply_script_faces(live.session, out.faces, live.face_changes);
            (void)apply_script_pictures(live.session, out.pictures, live.picture_changes);
            (void)apply_script_decorations(live.session, out.decorations, live.decoration_changes);
            if (live.apply_doors(out)) {
                // Wait for moving geometry, including the long elevator.
                for (int tick = 0;
                     std::ranges::any_of(live.session.doors,
                                         [](const auto& door) {
                                             return door.distance > 0 &&
                                                    door.progress != (door.open ? 1.f : 0.f);
                                         });
                     ++tick) {
                    check(tick < 1800, label + " stalled door");
                    if (walking) {
                        (void)live.advance({}, false, monsters, spells);
                        alive();
                    } else {
                        for (auto& door : live.session.doors) {
                            door.progress = door.open ? 1.f : 0.f;
                            world::stand_door(live.session, door);
                        }
                        world::rebuild_indoor_collision(live.session);
                    }
                }
            }
            if (walking && out.chest >= 0) {
                const auto trap = live.resolve_trap(out.chest);
                if (!trap.message.empty())
                    std::cout << trap.message << '\n';
            }
            if (out.chest >= 0)
                check(live.claim_chest(out.chest, random, items, standard, special),
                      label + " chest");
            deliver();
            if (walking && live.recover_from_defeat()) {
                const auto town = live.defeat_destination();
                if (map_memory_key(town) != map_memory_key(live.session.file_name))
                    load(town);
                live.arrive_at_refuge();
                check(live.camp() == RestResult::Rested, "could not rest at refuge");
                std::cout << "Recovered at " << town << " after a week" << '\n';
                return;
            }
            if (out.building != 0)
                enter(static_cast<int>(out.building));
            if (out.travel) {
                if (!out.travel->destination.empty())
                    load(out.travel->destination);
                if (walking)
                    live.arrive_at(*out.travel);
            }
            if (!out.message)
                return;
            request.sequence = out.message->resume_at;
        }
        throw std::runtime_error(label + " continuation loop");
    }

    void talk(std::uint16_t id) {
        for (const auto& person : live.occupants(room))
            for (std::size_t i = 0; i < person.topics.size(); ++i)
                if (topic_id(person, dialogue, i) == id) {
                    run(id, true);
                    return;
                }
        throw std::runtime_error("missing topic " + std::to_string(id) + " in " +
                                 std::to_string(room));
    }

    void fight(std::size_t index, int monster) {
        check(live.battle.alive(index) && live.session.actors.at(index).monster_id == monster,
              "missing monster " + std::to_string(monster));
        if (walking) {
            const int start_turn = live.hourglass_turn;
            for (int i = 0; i < 500 && live.battle.alive(index); ++i) {
                alive();
                if (live.prepare_strike()) {
                    live.turn_based = false;
                    const campaign::Target target{{}, 0, index};
                    walk_to({&target, 1});
                    live.turn_based = true;
                    const auto hit =
                        live.strike(monsters, items, random, standard, special, skills);
                    check(hit.member.has_value(), "no eligible attacker");
                }
                (void)live.advance({}, false, monsters, spells);
                if (std::ranges::none_of(live.party,
                                         [](const auto& member) { return member.can_act(); })) {
                    const auto [remaining, maximum] = live.battle.health_of(index);
                    throw std::runtime_error(
                        live.session.file_name + " party incapacitated after " +
                        std::to_string(live.hourglass_turn - start_turn) + " rounds, monster " +
                        std::to_string(monster) + " has " + std::to_string(remaining) + "/" +
                        std::to_string(maximum) + " HP");
                }
            }
            live.turn_based = false;
            alive();
            check(!live.battle.alive(index), "combat turn limit");
            std::cout << "Defeated " << monster << " after " << live.hourglass_turn - start_turn
                      << " rounds" << '\n';
        } else {
            for (std::size_t i = 0; i < 20000 && live.battle.alive(index); ++i) {
                const auto who = i % live.party.size();
                (void)live.battle.strike(index, live.party[who], live.packs[who], live.session,
                                         monsters, items, random, standard, special);
            }
        }
        check(!live.battle.alive(index), "unable to defeat " + std::to_string(monster));
        for (const int defeated : live.battle.take_kills())
            live.credit_kill(defeated);
        live.battle.award(live.party, 0);
        live.gold += live.battle.take_gold();
        for (const auto& item : live.battle.take_loot())
            live.script_item_state.pending.push_back(item);
        deliver();
    }

    void award(int id) const {
        check(live.script_state.awards.contains(id), "missing award " + std::to_string(id));
    }
    void item(int id) const { check(live.has_item(id), "missing item " + std::to_string(id)); }
    void oracle() {
        run(49);
        run(153);
    }

    void side_quests() {
        run(11);
        talk(296);
        check(live.script_state.bits.contains(126), "candelabra assignment");
        run(102);
        run(26);
        item(449);
        checkpoint();
        item(449);
        run(50);
        run(11);
        const int purse = live.gold;
        const int xp = live.party.front().experience;
        talk(297);
        award(39);
        check(!live.has_item(449) && live.gold == purse + 1000 &&
                  live.party.front().experience == xp + 2000,
              "candelabra reward");

        run(28);
        talk(3);
        item(489);
        run(101);
        run(9);
        run(41);
        item(543);
        run(51);
        run(28);
        const int before = live.gold;
        talk(4);
        award(53);
        check(live.gold == before + 2000, "Goblinwatch reward");

        // Map order A1..E3 matches the fifteen chronicle entries, 79..93.
        constexpr std::array<std::uint16_t, 15> kStones{
            210, 200, 210, 152, 212, 107, 213, 213, 223, 224, 223, 232, 227, 212, 240,
        };
        for (std::size_t i = 0; i < kStones.size(); ++i) {
            const std::string code{static_cast<char>('A' + i / 3), static_cast<char>('1' + i % 3)};
            go(code);
            run(kStones[i]);
            check(live.script_state.autonotes.contains(79 + static_cast<int>(i)),
                  code + " fragment");
            (void)live.settle_rewards();
            check(live.script_state.awards.contains(62) == (i + 1 == kStones.size()),
                  code + " puzzle");
            if (i == 7)
                checkpoint();
        }
        run(kStones.back());
        check(live.settle_rewards().empty(), "duplicate puzzle reward");
        checkpoint();
        award(39);
        award(53);
        award(62);
        const auto& state = live.script_state;
        for (const int id : {83, 126})
            check(!state.bits.contains(id) && state.resolved_quests.contains(id),
                  "side quest history");
        for (int id = 79; id <= 93; ++id)
            check(state.autonotes.contains(id), "lost fragment");
        std::cout << "Side quests passed, both hand-ins and fifteen obelisks reloaded\n";
    }

    void equip_starters() {
        for (std::size_t i = 0; i < live.party.size(); ++i) {
            auto& member = live.party[i];
            auto& pack = live.packs[i];
            const auto carried = pack.items();
            for (const auto& gear : carried) {
                const auto* row = items.at(static_cast<std::size_t>(gear.item_id));
                if (row == nullptr)
                    continue;
                const auto slot = slot_for(row->equip_type);
                if (slot == Slot::Count || member.equipped[static_cast<std::size_t>(slot)] != 0)
                    continue;
                check(equip(member, pack, slot, gear.x, gear.y, 1, 1, {}, {}), "starter equipment");
            }
        }
    }

    void opening_battle() {
        // Pick a living goblin by type. Spawn indices depend on the install.
        std::size_t target = kNoActor;
        float nearest = 1e9f;
        for (std::size_t i = 0; i < live.session.actors.size(); ++i) {
            const auto& actor = live.session.actors[i];
            if (actor.monster_id != 76 || !live.battle.alive(i))
                continue;
            const float distance = render::length(actor.position - live.camera.position);
            if (distance < nearest) {
                target = i;
                nearest = distance;
            }
        }
        check(target != kNoActor, "no opening encounter");
        fight(target, 76);
        check(live.hourglass_turn > 0, "missing combat turn");
    }

    void play(Run selection) {
        start();
        walking = selection == Run::Walk || selection == Run::Opening;
        if (walking) {
            check(data::load_spell_stats(dir, spells) == data::GameDataError::None &&
                      data::load_descriptions(dir, "SkillDes.txt", skills) ==
                          data::GameDataError::None,
                  "load combat tables");
            equip_starters();
        }
        if (selection == Run::SideQuests)
            side_quests();
        first_assignment();
        if (selection == Run::Opening) {
            check(live.script_state.resolved_quests.contains(110) && !live.has_item(433),
                  "first council assignment incomplete");
            std::cout << "Opening passed, " << events << " events, " << steps
                      << " movement ticks\n";
            return;
        }
        council_assignments();
        council_access();
        restore_oracle();
        recover_ritual();
        hive();
        if (selection == Run::SideQuests) {
            const auto& state = live.script_state;
            const auto report = audit_completion(completion_manifest(), state.resolved_quests,
                                                 state.awards, state.autonotes);
            check(report.quests.done >= 19 && report.awards.done >= 13 &&
                      report.autonotes.done >= 15,
                  "extended journal regression");
        }
        std::cout << "Campaign passed, " << events << " events, " << transfers << " transfers\n";
    }

    void first_assignment() {
        run(11);
        talk(1);
        if (walking) {
            check(live.script_state.resolved_quests.contains(81) && live.has_item(505),
                  "first audience must resolve the opening request and keep the letter");
            checkpoint();
            check(live.script_state.resolved_quests.contains(81) && live.has_item(505),
                  "first audience lost on reload");
            opening_battle();
            go("E2");
            run(90);
            run(5);
            run(6);
            run(16);
            item(487);
            if (live.session.indoor())
                run(20);
            go("E3");
        }
        run(103);
        if (walking) {
            // Cross the sliding bridge, descend in the lift and use the D07 key.
            constexpr std::array<std::uint16_t, 21> kSwitches{
                2, 3, 91, 4, 6, 7, 8, 40, 31, 9, 10, 11, 12, 14, 15, 16, 17, 18, 19, 20, 21,
            };
            for (const auto id : kSwitches)
                run(id);
            check(!live.has_item(487), "lower door did not consume the key");
        }
        run(48);
        item(433);
        if (live.session.indoor())
            run(90);
        go("D3");
        run(43);
        talk(9);
        talk(10);
        go("E2");
        run(30);
        talk(51);
        talk(52);
        award(3);
        if (walking) {
            run(11);
            data::BuildingStatsTable buildings;
            check(data::load_building_stats(dir, buildings) == data::GameDataError::None,
                  "training halls");
            for (const auto& building : buildings.entries()) {
                if (building.id != room || !is_training(building))
                    continue;
                for (auto& member : live.party) {
                    while (true) {
                        const auto offer = training_offer(building, member);
                        if (offer.to_level == 0 || offer.experience_needed > 0 ||
                            live.gold < offer.cost)
                            break;
                        live.gold -= offer.cost;
                        train(member);
                    }
                    const int held = member.equipped[static_cast<std::size_t>(Slot::Weapon)];
                    if (held <= 0)
                        continue;
                    const auto* weapon = items.at(static_cast<std::size_t>(held));
                    if (weapon == nullptr)
                        continue;
                    if (const auto skill = member.skills.find(weapon->skill_group);
                        skill != member.skills.end()) {
                        while (train_skill(skill->second, member.skill_points)) {
                            // Spend only the points earned at this hall.
                        }
                    }
                }
            }
            check(live.party.front().level > 1, "training failed");
            std::cout << "Training reached level " << live.party.front().level << '\n';
        }
    }

    void council_assignments() {
        go("D1");
        run(34);
        talk(79);
        run(10);
        go("C1");
        run(31);
        run(33);
        talk(32);
        run(34);
        talk(87);
        go("B1");
        run(8);
        run(14);
        talk(96);
        run(94);
        fight(0, 30);
        item(506);
        run(1);
        go("B2");
        run(10);
        run(68);
        item(499);
        go("C1");
        run(34);
        talk(89);
        award(7);
        go("C2");
        run(14);
        run(16);
        run(211);
        talk(61);
        talk(62);
        award(4);
        go("C3");
        run(8);
        go("D3");
        run(8);
        run(43);
        talk(11);
        award(2);
        go("E3");
        run(15);
        go("D1");
        run(34);
        talk(80);
        award(6);
        checkpoint();
    }

    void council_access() {
        go("A3");
        run(90);
        run(32);
        item(550);
        run(30);
        run(31);
        run(8);
        run(20);
        go("C1");
        run(33);
        talk(33);
        award(5);
        go("C2");
        run(49);
        talk(380);
        go("D3");
        run(43);
        talk(101);
        item(485);
        go("B1");
        run(90);
        fight(0, 18);
        fight(1, 18);
        run(40);
        item(502);
        run(60);
        go("C2");
        run(49);
        talk(380);
        award(32);
        run(153);
        run(3);
        talk(73);
        run(50);
    }

    void restore_oracle() {
        go("E1");
        run(90);
        run(59);
        item(551);
        run(61);
        go("C3");
        run(91);
        run(57);
        item(552);
        run(60);
        go("B1");
        run(93);
        run(62);
        item(553);
        run(19);
        go("C2");
        oracle();
        run(14);
        run(5);
        run(15);
        run(16);
        run(17);
        run(3);
        talk(76);
        award(33);
        run(50);
    }

    void recover_ritual() {
        go("B3");
        run(90);
        run(45);
        run(43);
        run(41);
        item(456);
        run(17);
        go("C2");
        oracle();
        run(3);
        talk(76);
        award(34);
        talk(77);
        run(50);
        go("D3");
        run(43);
        talk(26);
        run(231);
        item(446);
        run(43);
        talk(27);
        item(461);
        run(42);
        award(35);
        talk(30);
        item(544);
        checkpoint();
    }

    void hive() {
        go("A1");
        run(90);
        run(42);
        item(570);
        run(6);
        run(60);
        check(!live.won(), "early victory");
        fight(0, 173);
        check(!live.script_state.bits.contains(202), "reactor counted as Queen");
        fight(1, 172);
        check(live.script_state.bits.contains(202), "Queen defeat missing");
        run(60);
        check(live.won() && !live.has_item(544), "ending");
        checkpoint();
        check(live.won(), "ending lost after reload");
        for (const int id : {2, 3, 4, 5, 6, 7, 32, 33, 34, 35, 36, 58})
            award(id);
        const auto& state = live.script_state;
        check(state.resolved_quests.contains(81) && state.resolved_quests.contains(82),
              "opening quest history");
        run(48);
        run(90);
        check(data::map_code_of(live.session.file_name) == "A1", "Hive reopened");
        const auto report = audit_completion(completion_manifest(), state.resolved_quests,
                                             state.awards, state.autonotes);
        check(report.quests.done >= 17 && report.awards.done >= 11, "main journal regression");
        std::cout << "Journal " << report.quests.done << "/" << report.quests.total << " quests, "
                  << report.awards.done << "/" << report.awards.total << " awards, "
                  << report.autonotes.done << "/" << report.autonotes.total << " notes ("
                  << report.percent() << "%)\n";
    }
};
}  // namespace

int main(int argc, const char* const* argv) {
    try {
        Campaign{}.play(mode(argc, argv));
        return EXIT_SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "Campaign failed, " << e.what() << '\n';
        return EXIT_FAILURE;
    }
}
