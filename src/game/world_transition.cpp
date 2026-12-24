#include "game/game_session.hpp"

#include <limits>
#include <utility>

namespace starhaven::game {

bool GameSession::enter_map(world::MapSession&& next, const data::MonsterStatsTable& monsters,
                            const data::ItemStatsTable& items, assets::AssetCache& cache,
                            MapMemories* snapshot_maps, TravelCost cost) {
    if (next.file_name.empty() || cost.days < 0 ||
        cost.days > std::numeric_limits<int>::max() / kHoursPerDay || cost.fare < 0 ||
        (cost.fare > 0 && cost.fare > gold))
        return false;
    const bool loading = snapshot_maps != nullptr;
    const auto use = loading ? MapMemoryUse::SavedSnapshot : MapMemoryUse::Revisit;
    const auto arrival = clock.day() + cost.days;
    const auto key = map_memory_key(next.file_name);
    const auto source = map_memory_key(session.file_name);
    const auto& memories = loading ? *snapshot_maps : map_memory;
    const auto it = memories.find(key);
    const MapMemory* prior = it == memories.end() ? nullptr : &it->second;
    std::optional<MapMemory> departure;
    if (!loading && !source.empty()) {
        departure = capture_map_memory(session, battle, opened_chests, clock.day(), script_loot);
        if (key == source)
            prior = &*departure;
    }
    const bool expired = prior != nullptr && memory_expired(*prior, use, arrival, next.refill_days);
    if (prior != nullptr && !expired &&
        (!valid_script_loot(prior->loot, next, items) ||
         !prepare_population(*prior, next, monsters, cache)))
        return false;

    // Every fallible resource lookup has finished. Commit travel and the
    // old map together, using departure and arrival dates respectively.
    if (loading)
        map_memory = std::move(*snapshot_maps);
    else if (departure)
        map_memory[source] = std::move(*departure);
    // A switch number is local to the dungeon. Store parked switches
    // above the byte-sized script IDs in the existing save variable bank.
    // The active map keeps the original unqualified IDs for older saves.
    if (!loading) {
        auto& vars = script_state.variables;
        for (int id = 105; id < 205; ++id) {
            const auto key_for = [id](int map) { return 1024 + 256 * map + id; };
            const auto valid = [](int map) { return map > 0 && map <= 65535; };
            if (valid(session.map_id)) {
                const auto parked = key_for(session.map_id);
                if (const auto active = vars.find(id); active != vars.end())
                    vars[parked] = active->second;
                else
                    vars.erase(parked);
            }
            vars.erase(id);
            if (valid(next.map_id)) {
                if (const auto stored = vars.find(key_for(next.map_id)); stored != vars.end()) {
                    if (!expired)
                        vars[id] = stored->second;
                    vars.erase(stored);
                }
            }
        }
    }
    gold -= cost.fare;
    clock.advance_hours(cost.days * kHoursPerDay);
    session = std::move(next);
    opened_chests.clear();
    script_loot = {};
    launches.clear();
    script_object_effects.clear();
    fall_speed = 0;
    const auto count = static_cast<std::uint32_t>(session.actors.size());
    mob.reset(session, monsters, count + 1u);
    battle.reset(session, monsters, count + 7u);
    shown_kind.assign(count, world::MonsterAnimation::Stand);
    if (expired) {
        const auto scope = script_scope(session.file_name);
        decoration_changes.erase(scope);
        face_changes.erase(scope);
        picture_changes.erase(scope);
        map_memory.erase(key);
    }
    if (const auto memory = map_memory.find(key); memory != map_memory.end()) {
        (void)restore_map_memory(memory->second, use, arrival, session, battle, opened_chests,
                                 shown_kind, &script_loot);
    } else {
        bool moved = false;
        for (auto& door : session.doors) {
            if ((static_cast<unsigned>(door.attributes) & 1u) != 0) {
                door.open = true;
                door.progress = 1;
                world::stand_door(session, door);
                moved = true;
            }
        }
        if (moved)
            world::rebuild_indoor_collision(session);
    }
    if (!loading) {
        session.progress.next_refill = session.refill_days > 0
                                           ? arrival + session.refill_days
                                           : std::numeric_limits<std::int64_t>::max();
        restore_script_decorations(session, decoration_changes);
        restore_script_faces(session, face_changes);
        restore_script_pictures(session, picture_changes);
    }
    return true;
}
}  // namespace starhaven::game
