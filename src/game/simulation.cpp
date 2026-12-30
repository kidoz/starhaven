#include "game/game_session.hpp"

#include <utility>

namespace starhaven::game {

std::string GameSession::defeat_destination() const {
    // A region with shops can itself be the battlefield. In that case
    // use the starting town instead of reviving beside the same enemies.
    if (!visited_towns.empty() &&
        map_memory_key(visited_towns.back()) != map_memory_key(session.file_name))
        return visited_towns.back();
    return std::string(kNewGameMap);
}

bool GameSession::wait_turn() {
    if (!turn_based || pending_round)
        return false;
    pending_round = true;
    return true;
}

bool GameSession::prepare_strike() {
    if (party_recovery > 0) {
        (void)wait_turn();
        return false;
    }
    return !turn_based || !pending_round;
}

void GameSession::step_camera(render::Camera& view, float& velocity, const MoveInput& in,
                              bool fly) const {
    const auto terrain = [&](float x, float z) -> std::optional<float> {
        if (!session.outdoor())
            return std::nullopt;
        return session.terrain_height_at(x, z);
    };
    const auto obstacles = [&](render::Vec3 from, render::Vec3 to) {
        for (std::size_t i = 0; i < session.actors.size(); ++i) {
            const auto& actor = session.actors[i];
            if (!battle.alive(i) || from.y + kBodyHeight <= actor.position.y)
                continue;
            const auto body = actor_body(session, actor);
            if (from.y < actor.position.y + body.height)
                to = push_out_of(to, actor.position, body.radius + kPartySpacing - kMonsterRadius);
        }
        return slide_scenery(session, from, to, kBodyRadius, kBodyHeight);
    };
    step_player(view, velocity, fly, in, session.collision, terrain, obstacles);
}
SimulationResult GameSession::advance(const MoveInput& in, bool fly,
                                      const data::MonsterStatsTable& monster_stats,
                                      const data::SpellStatsTable& spell_stats) {
    // Spell-borne flight counts as the flag while it lasts; the spell's
    // own words keep it outdoors.
    const bool fly_now = fly || (session.outdoor() && clock.minutes() < fly_until);
    if (!turn_based)
        step_camera(camera, fall_speed, in, fly_now);
    SimulationResult result;
    constexpr float kRoundSeconds = 1.0f;
    const float round_time = pending_round ? kRoundSeconds : 0.0f;
    const float sim_dt = turn_based ? round_time : in.dt;
    if (turn_based && pending_round)
        ++hourglass_turn;
    pending_round = false;
    if (sim_dt <= 0)
        return result;
    result.elapsed = sim_dt;
    mob.update(sim_dt, session, camera.position,
               [&](std::size_t actor) { return battle.alive(actor) && battle.can_move(actor); });
    result.message = battle.update(sim_dt, session, monster_stats, spell_stats, party,
                                   camera.position, clock.minutes());
    party_recovery = std::max(0.0f, party_recovery - sim_dt);
    clock.advance_seconds(sim_dt);
    game::advance_launches(launches, sim_dt);
    game::advance_script_loot(script_loot, sim_dt, session);
    auto object_step = script_object_effects.advance(sim_dt, session, battle, monster_stats,
                                                     script_loot, camera.position);
    game::apply_event_object_party_contact(object_step, party);
    result.sounds = std::move(object_step.sound_ids);
    // Doors travel between their stations at the file's own
    // open and close speeds, read as world units a second;
    // collision follows the geometry while anything slides.
    bool doors_sliding = false;
    for (auto& door : session.doors) {
        const float target = door.open ? 1.0f : 0.0f;
        if (door.progress == target || door.distance <= 0) {
            continue;
        }
        const int speed = door.open ? door.open_speed : door.close_speed;
        const float rate =
            speed > 0 ? static_cast<float>(speed) / static_cast<float>(door.distance) : 2.0f;
        const float step = rate * sim_dt;
        door.progress = door.progress < target ? std::min(target, door.progress + step)
                                               : std::max(target, door.progress - step);
        world::stand_door(session, door);
        doors_sliding = true;
    }
    if (doors_sliding) {
        world::rebuild_indoor_collision(session);
    }

    return result;
}

std::string GameSession::update_hirelings() {
    std::string message;
    // The day turns: the cook makes food, the healer makes rounds, the
    // dawn casters cast — each at their row's own numbers — and every
    // seventh day the wages fall due, the cost column's own unit.
    if (clock.day() > last_hire_day) {
        last_hire_day = clock.day();
        for (const auto& h : hirelings) {
            if (h.benefit.food_per_day > 0 && party_food < h.benefit.food_cap) {
                party_food = std::min(party_food + h.benefit.food_per_day, h.benefit.food_cap);
            }
            for (auto& member : party) {
                const bool beyond = member.dead() || member.affliction == "Stone" ||
                                    member.affliction == "Eradicated";
                if (h.benefit.heal_level >= 3 || (h.benefit.heal_level >= 1 && !beyond)) {
                    member.hit_points = member.max_hit_points;
                }
                if (h.benefit.heal_level >= 3 || (h.benefit.heal_level >= 2 && !beyond)) {
                    member.poisoned = 0;
                    member.diseased = 0;
                    member.affliction.clear();
                }
                if (h.benefit.bless_hours > 0) {
                    member.bless_until = std::max(
                        member.bless_until,
                        clock.minutes() +
                            static_cast<std::int64_t>(h.benefit.bless_hours) * kMinutesPerHour);
                }
                if (h.benefit.heroism_hours > 0) {
                    member.heroism_until = std::max(
                        member.heroism_until,
                        clock.minutes() +
                            static_cast<std::int64_t>(h.benefit.heroism_hours) * kMinutesPerHour);
                }
            }
            // The Wind Master's daily Fly, at the row's written hours;
            // that it lifts at dawn is the engine's reading of "once
            // per day".
            if (h.benefit.fly_hours > 0) {
                fly_until = std::max(fly_until, clock.minutes() +
                                                    static_cast<std::int64_t>(h.benefit.fly_hours) *
                                                        kMinutesPerHour);
            }
        }
        if (!hirelings.empty() && clock.day() >= next_wage_day) {
            next_wage_day += 7 * ((clock.day() - next_wage_day) / 7 + 1);
            int wages = 0;
            for (const auto& h : hirelings) {
                wages += h.weekly_cost;
            }
            if (gold >= wages) {
                gold -= wages;
                message = "You pay " + std::to_string(wages) + " gold in wages";
            } else {
                hirelings.clear();
                message = "Unpaid, your followers leave";
            }
        }
    }

    // A fool's luck and an enchanter's wards lie on the party while they
    // are kept, reapplied as floors the way a fountain's blessing is.
    for (const auto& h : hirelings) {
        for (auto& member : party) {
            if (h.benefit.luck_bonus > 0) {
                auto& luck =
                    member.temp_attributes[static_cast<std::size_t>(game::Attribute::Luck)];
                luck = std::max(luck, h.benefit.luck_bonus);
            }
            if (h.benefit.elemental_protection > 0) {
                for (const auto element : {
                         data::Resistance::Fire,
                         data::Resistance::Electricity,
                         data::Resistance::Cold,
                         data::Resistance::Poison,
                     }) {
                    auto& ward = member.temp_resistances[static_cast<std::size_t>(element)];
                    ward = std::max(ward, h.benefit.elemental_protection);
                }
            }
        }
    }

    return message;
}

bool GameSession::refill_if_due(const data::MonsterStatsTable& monster_stats,
                                assets::AssetCache& cache) {
    // The map refills on its own interval, whether the party slept
    // through it or walked through it. A map that ships spawn points
    // rolls new groups at them — the day salts the seed, so each refill
    // is its own — and one that ships placed monsters stands them back
    // up.
    auto& next_refill = session.progress.next_refill;
    if (session.refill_days <= 0 || next_refill < 0 || clock.day() < next_refill)
        return false;
    if (!session.monster_spawns.empty()) {
        world::respawn_monsters(monster_stats, cache,
                                static_cast<std::uint32_t>(session.map_id) * 2654435761U +
                                    static_cast<std::uint32_t>(clock.day()),
                                session);
        mob.reset(session, monster_stats, static_cast<std::uint32_t>(session.actors.size()) + 1u);
        battle.reset(session, monster_stats,
                     static_cast<std::uint32_t>(session.actors.size()) + 7u);
        shown_kind.assign(session.actors.size(), world::MonsterAnimation::Stand);
    } else {
        battle.refill();
    }
    next_refill = clock.day() + session.refill_days;
    return true;
}

}  // namespace starhaven::game
