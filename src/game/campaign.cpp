#include "game/game_session.hpp"

#include <algorithm>
#include <limits>

#include "game/travel.hpp"

namespace starhaven::game {

namespace {
// EVT variable numbers are bytes. Keep engine-only values outside that
// range in the existing save's var records.
constexpr int kStableVisits = 256;
constexpr int kFirstStable = 48;
constexpr int kLastStable = 56;
constexpr int kQueen = 172;
constexpr int kQueenDefeated = 202;
constexpr int kLibrary = 168;
constexpr int kAudience = 553;
constexpr int kEmptyLibrary = 554;
}  // namespace

void GameSession::credit_kill(int monster_id) {
    update_month();
    kills_this_month.insert(monster_id);
    // MM6 1.2, VA 0x4031b3. The next comparison (173) is the reactor.
    if (monster_id == kQueen)
        script_state.bits.insert(kQueenDefeated);
}

std::optional<std::uint16_t> GameSession::council_event(int room) const {
    // OUTC2's transfer has no clickable face. Offer it through the council.
    if (room == 165 && map_memory_key(session.file_name) == "outc2.odm" &&
        script_state.bits.contains(167) && session.script.defines(153))
        return 153;
    return std::nullopt;
}

bool GameSession::claim_chest(int chest, const data::RandomItemTable& random_items,
                              const data::ItemStatsTable& items,
                              const data::StandardBonusTable& standard,
                              const data::SpecialBonusTable& special) {
    if (chest < 0 || static_cast<std::size_t>(chest) >= session.chest_items.size() ||
        opened_chests.contains(chest))
        return false;
    auto rewards =
        chest_contents(session.chest_items[static_cast<std::size_t>(chest)],
                       static_cast<std::size_t>(session.treasure_level), random_items, items,
                       standard, special, (static_cast<std::uint32_t>(chest) + 1u) * 40503U);
    std::erase_if(rewards, [&](const auto& item) {
        return item.item_id <= 0 || items.at(static_cast<std::size_t>(item.item_id)) == nullptr;
    });
    return claim_chest_items(chest, rewards, opened_chests, script_item_state);
}

bool GameSession::won() const {
    return script_state.awards.contains(36) && script_state.bits.contains(237);
}

bool GameSession::has_item(int item_id) const {
    for (const auto& pack : packs) {
        if (std::ranges::any_of(pack.items(),
                                [=](const auto& item) { return item.item_id == item_id; }))
            return true;
    }
    return std::ranges::any_of(script_item_state.pending,
                               [=](const auto& item) { return item.item_id == item_id; });
}

int GameSession::audience(int building_id) {
    if (building_id != kLibrary && building_id != kAudience && building_id != kEmptyLibrary)
        return building_id;
    if (script_state.bits.contains(177))
        return kEmptyLibrary;
    // The table seats NPC 12 in the second room. Use the reward of topic
    // 27 as the trigger. This condition is a StarHaven interpretation.
    if (has_item(461))
        script_state.awards.insert(35);
    return script_state.awards.contains(35) ? kAudience : kLibrary;
}

int GameSession::survey_stable(int building_id) {
    if (building_id < kFirstStable || building_id > kLastStable ||
        !script_state.bits.contains(116) || script_state.awards.contains(6))
        return 0;
    // Topic 79 opens the assignment. Topic 80 requires bit 117, which
    // no EVT sets. Count distinct open counters after acceptance.
    script_state.variables[kStableVisits + building_id - kFirstStable] = 1;
    int count = 0;
    for (int id = kFirstStable; id <= kLastStable; ++id)
        count += script_state.variables.contains(kStableVisits + id - kFirstStable) ? 1 : 0;
    if (count == kLastStable - kFirstStable + 1)
        script_state.bits.insert(117);
    return count;
}

std::vector<world::SessionNpc> GameSession::occupants(int building_id) const {
    std::vector<world::SessionNpc> result;
    std::set<int> seated;
    const auto seat = [&](world::SessionNpc person) {
        if (!seated.insert(person.npc_id).second)
            return;
        for (std::size_t i = 0; i < person.topics.size(); ++i) {
            const auto it = script_state.npc_topics.find({person.npc_id, static_cast<int>(i)});
            if (it != script_state.npc_topics.end())
                person.topics[i] = it->second;
        }
        result.push_back(std::move(person));
    };
    for (const auto& room : session.buildings) {
        for (const auto& person : room.people) {
            const auto moved = script_state.npc_places.find(person.npc_id);
            const auto where =
                moved == script_state.npc_places.end() ? room.building_id : moved->second;
            if (where == building_id)
                seat(person);
        }
    }
    for (const auto& person : session.everyone) {
        const auto moved = script_state.npc_places.find(person.npc_id);
        if (moved != script_state.npc_places.end() && moved->second == building_id)
            seat(person);
    }
    return result;
}

WalkOutcome GameSession::interact(const world::MapScript& global_script,
                                  ScriptContinuation& request, int selected,
                                  const data::ItemStatsTable& items,
                                  ScriptItemGenerator* generator) {
    script_state.gold = gold;
    script_state.food = party_food;
    script_state.items.clear();
    for (const auto& pack : packs)
        for (const auto& item : pack.items())
            script_state.items.push_back(item.item_id);
    for (const auto& item : script_item_state.pending)
        script_state.items.push_back(item.item_id);
    for (std::size_t i = 0; i < party.size(); ++i)
        party[i].quick_spell = quick[i];
    auto outcome = walk_party_event(request.global ? global_script : session.script, request,
                                    script_state, party, selected, generator);
    apply_script_items(outcome.item_changes, packs, script_item_state, items);
    outcome.gold_found = settle_script_gold(
        script_state, outcome, best_hired(hirelings, &HireBenefit::gold_percent), gold);
    party_food = script_state.food;
    if (script_state.experience > 0) {
        const auto base = std::exchange(script_state.experience, 0);
        const auto bonus = best_hired(hirelings, &HireBenefit::experience_percent);
        const auto paid = std::int64_t{base} + std::int64_t{base} * bonus / 100;
        outcome.experience_paid =
            static_cast<int>(std::min<std::int64_t>(paid, std::numeric_limits<int>::max()));
        for (auto& member : party)
            member.experience = static_cast<int>(
                std::min<std::int64_t>(member.experience + paid, std::numeric_limits<int>::max()));
    }
    if (outcome.building != 0 && outcome.building <= std::numeric_limits<int>::max())
        outcome.building = static_cast<std::uint32_t>(audience(static_cast<int>(outcome.building)));
    return outcome;
}

void GameSession::arrive_at_start() {
    camera.position = session.spawn;
    if (session.outdoor()) {
        // Use the authored arrival point, including elevated platforms. A
        // district without a marker gets the nearest dry cell to the centre.
        const auto start =
            std::ranges::find(session.decorations, "Party Start", &world::SessionDecoration::name);
        if (start != session.decorations.end()) {
            camera.position = start->position;
        } else {
            constexpr std::size_t kDim = world::OdmTerrain::kGridDim;
            constexpr render::TerrainScale kScale{};
            float best = std::numeric_limits<float>::max();
            for (std::size_t row = 0; row < kDim - 1; ++row) {
                for (std::size_t col = 0; col < kDim - 1; ++col) {
                    const auto tile = session.terrain.tilemap[row * kDim + col];
                    if (session.water_tile[tile])
                        continue;
                    const float x =
                        (static_cast<float>(col) + 0.5f) * kScale.cell_size - kScale.origin();
                    const float z =
                        kScale.origin() - (static_cast<float>(row) + 0.5f) * kScale.cell_size;
                    const float distance = x * x + z * z;
                    if (distance < best) {
                        camera.position = {x, 0, z};
                        best = distance;
                    }
                }
            }
        }
        camera.position.y = std::max(
            camera.position.y, session.terrain_height_at(camera.position.x, camera.position.z));
    }
    camera.position.y += kEyeHeight;
    camera.pitch = 0;
    fall_speed = 0;
}

std::vector<TravelRoute> overland_routes(std::string_view origin, const data::MapStatsTable& maps) {
    const auto here = data::map_code_of(origin);
    std::vector<TravelRoute> routes;
    if (here.empty())
        return routes;
    for (const auto& row : maps.entries()) {
        const auto there = data::map_code_of(row.file_name);
        if (there.empty() || row.placeholder())
            continue;
        if (std::abs(here[0] - there[0]) + std::abs(here[1] - there[1]) != 1)
            continue;
        TravelRoute route;
        route.map_file = row.file_name;
        route.destination = data::cp1252_to_utf8(row.name);
        route.days = 5;
        route.leaves.fill(true);
        routes.push_back(std::move(route));
    }
    return routes;
}
}  // namespace starhaven::game
