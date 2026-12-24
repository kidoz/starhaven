#include "game/map_memory.hpp"

#include <algorithm>

#include "game/combat.hpp"

namespace starhaven::game {

std::string map_memory_key(std::string_view file) {
    std::string key{file};
    for (char& letter : key) {
        if (letter >= 'A' && letter <= 'Z') {
            letter = static_cast<char>(letter + ('a' - 'A'));
        }
    }
    return key;
}

MapMemory capture_map_memory(const world::MapSession& session, const Battle& battle,
                             const std::set<int>& opened_chests, std::int64_t day,
                             const ScriptLootState& loot) {
    MapMemory memory;
    memory.opened_chests = opened_chests;
    memory.remembered_day = day;
    memory.loot = loot;
    memory.progress = session.progress;
    for (const auto& door : session.doors) {
        if (door.open) {
            memory.open_doors.push_back(door.id);
        }
    }
    for (std::size_t i = 0; i < session.actors.size(); ++i) {
        if (!battle.alive(i)) {
            memory.dead.push_back(i);
        }
    }
    return memory;
}

MapMemories load_map_memories(std::span<const SaveState::RememberedMap> records) {
    MapMemories memories;
    for (const auto& record : records) {
        memories[map_memory_key(record.file)] = {
            record.opened_chests, record.open_doors, record.dead,
            record.day,           record.loot,       record.progress,
        };
    }
    return memories;
}

std::vector<SaveState::RememberedMap> save_map_memories(const MapMemories& memories,
                                                        std::string_view active_file,
                                                        const MapMemory& active) {
    std::vector<SaveState::RememberedMap> records;
    const auto active_key = map_memory_key(active_file);
    for (const auto& [file, memory] : memories) {
        const auto key = map_memory_key(file);
        if (key != active_key) {
            records.push_back({
                key,
                memory.remembered_day,
                memory.opened_chests,
                memory.open_doors,
                memory.dead,
                memory.loot,
                memory.progress,
            });
        }
    }
    records.push_back({
        active_key,
        active.remembered_day,
        active.opened_chests,
        active.open_doors,
        active.dead,
        active.loot,
        active.progress,
    });
    return records;
}

bool memory_expired(const MapMemory& memory, MapMemoryUse use, std::int64_t arrival_day,
                    int refill_days) noexcept {
    return use == MapMemoryUse::Revisit && refill_days > 0 &&
           arrival_day >= memory.remembered_day &&
           static_cast<std::uint64_t>(arrival_day) -
                   static_cast<std::uint64_t>(memory.remembered_day) >=
               static_cast<std::uint64_t>(refill_days);
}

bool prepare_population(const MapMemory& memory, world::MapSession& session,
                        const data::MonsterStatsTable& monsters, assets::AssetCache& cache) {
    const auto& progress = memory.progress;
    if (progress.population_seed && progress.population_seed != session.progress.population_seed) {
        world::respawn_monsters(monsters, cache, *progress.population_seed, session);
        if (progress.population_seed != session.progress.population_seed)
            return false;
    }
    for (const auto& actor : progress.summons) {
        if (!world::summon_actor(monsters, cache, actor.monster_id, actor.position, session))
            return false;
    }
    return true;
}

MapMemoryResult restore_map_memory(const MapMemory& memory, MapMemoryUse use,
                                   std::int64_t arrival_day, world::MapSession& session,
                                   Battle& battle, std::set<int>& opened_chests,
                                   std::span<world::MonsterAnimation> shown_kind,
                                   ScriptLootState* loot) {
    if (memory_expired(memory, use, arrival_day, session.refill_days)) {
        if (loot != nullptr)
            *loot = {};
        return MapMemoryResult::Expired;
    }

    const auto seed = session.progress.population_seed;
    session.progress = memory.progress;
    if (!session.progress.population_seed)
        session.progress.population_seed = seed;
    std::erase_if(session.objects, [&](const auto& object) {
        return session.progress.collected.contains(object.source_index);
    });
    opened_chests = memory.opened_chests;
    if (loot != nullptr)
        *loot = memory.loot;
    for (auto& door : session.doors) {
        door.open = std::ranges::find(memory.open_doors, door.id) != memory.open_doors.end();
        door.progress = door.open ? 1.0f : 0.0f;
        world::stand_door(session, door);
    }
    if (!session.doors.empty()) {
        world::rebuild_indoor_collision(session);
    }
    for (const std::size_t actor : memory.dead) {
        battle.kill(actor);
        if (actor < shown_kind.size()) {
            shown_kind[actor] = world::MonsterAnimation::Death;
        }
    }
    return MapMemoryResult::Restored;
}

}  // namespace starhaven::game
