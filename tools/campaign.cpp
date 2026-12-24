// Install-backed campaign regression. Choose targets and issue commands,
// without injecting inventory, journal entries or quest bits.
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include "core/data/game_data.hpp"
#include "core/lod/lod_archive.hpp"
#include "core/platform/paths.hpp"
#include "game/completion.hpp"
#include "game/conversation.hpp"
#include "game/game_session.hpp"
#include "game/inspect.hpp"
#include "game/new_game.hpp"
#include "game/travel.hpp"

namespace {
using namespace starhaven;
using namespace starhaven::game;

void check(bool ok, const std::string& reason) {
    if (!ok)
        throw std::runtime_error(reason);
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
        data::NameTable names;
        data::TextTable table;
        constexpr auto kLoaded = data::GameDataError::None;
        check(data::load_map_stats(dir, maps) == kLoaded &&
                  data::load_item_stats(dir, items) == kLoaded &&
                  data::load_text_table(dir, "MONSTERS.TXT", table) == kLoaded &&
                  data::load_names(dir, names) == kLoaded &&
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
        check(make_new_game_state(make_party(names, 1), true, fresh), "new game");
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
        bool found = false;
        visit_event_faces(map, [&](std::uint16_t event, std::size_t, render::Vec3 centre) {
            if (!found && event == id)
                found = aim_at(id, centre);
        });
        if (found)
            return true;
        for (const auto& d : map.decorations) {
            if (!d.visible() || d.event_id != id)
                continue;
            auto centre = d.position;
            const auto* type = map.decoration_types.at(d.descriptor_id);
            centre.y += type == nullptr ? 32.f : static_cast<float>(type->height) * 0.5f;
            if (aim_at(id, centre))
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
            if (out.chest >= 0)
                check(live.claim_chest(out.chest, random, items, standard, special),
                      label + " chest");
            deliver();
            if (out.building != 0)
                enter(static_cast<int>(out.building));
            if (out.travel && !out.travel->destination.empty())
                load(out.travel->destination);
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
        for (std::size_t i = 0; i < 20000 && live.battle.alive(index); ++i) {
            const auto who = i % live.party.size();
            (void)live.battle.strike(index, live.party[who], live.packs[who], live.session,
                                     monsters, items, random, standard, special);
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

    void play() {
        start();
        council_assignments();
        council_access();
        restore_oracle();
        recover_ritual();
        hive();
    }

    void council_assignments() {
        run(11);
        talk(1);
        run(103);
        run(48);
        item(433);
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
        std::cout << "Journal " << report.quests.done << "/" << report.quests.total << " quests, "
                  << report.awards.done << "/" << report.awards.total << " awards, "
                  << report.autonotes.done << "/" << report.autonotes.total << " notes ("
                  << report.percent() << "%)\n";
        std::cout << "Campaign passed, " << events << " events, " << transfers << " transfers\n";
    }
};
}  // namespace

int main() {
    try {
        Campaign{}.play();
        return EXIT_SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "Campaign failed, " << e.what() << '\n';
        return EXIT_FAILURE;
    }
}
