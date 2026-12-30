#include "game/game_session.hpp"
#include "game/fire_dark.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace starhaven::game {

void GameSession::initialize_timers() {
    last_poison_hour = fatigue_hour = clock.minutes() / kMinutesPerHour;
    last_hire_day = clock.day();
    kill_month = clock.day() / 28;
    if (session.progress.next_refill < 0)
        session.progress.next_refill = session.refill_days > 0
                                           ? clock.day() + session.refill_days
                                           : std::numeric_limits<std::int64_t>::max();
}

void GameSession::update_month() {
    const auto month = clock.day() / 28;
    if (kill_month != month) {
        kills_this_month.clear();
        kill_month = month;
    }
}

void GameSession::tick_conditions() {
    // Poison gnaws by the hour: its level in hit points, down to the
    // floor but not through it — the last point stands until a cure or
    // the wound that finishes it. The rate is this engine's; the levels
    // are the tables'. `inferred`
    if (clock.minutes() / 60 > last_poison_hour) {
        last_poison_hour = clock.minutes() / 60;
        for (auto& member : party) {
            if (member.poisoned > 0 && member.hit_points > 1) {
                member.hit_points = std::max(1, member.hit_points - member.poisoned);
            }
            // Disease is poison's slower sibling: half the pace.
            if (member.diseased > 0 && last_poison_hour % 2 == 0 && member.hit_points > 1) {
                member.hit_points = std::max(1, member.hit_points - member.diseased);
            }
        }
    }
}

bool GameSession::apply_sight_spell(int spell_id, int points, int rank) {
    if (points <= 0 || rank < 0 || rank > 2)
        return false;
    const auto now = clock.minutes();
    if (spell_id == kSpellTorchLight) {
        torch_until = std::max(torch_until,
                               now + static_cast<std::int64_t>(points) * kFireBuffMinutesPerPoint);
        return true;
    }
    if (spell_id == 12) {
        eye_rank = now < eye_until ? std::max(eye_rank, rank) : rank;
        eye_until = std::max(eye_until, now + static_cast<std::int64_t>(points) * kMinutesPerHour);
        return true;
    }
    return false;
}

int GameSession::map_eye_rank() const {
    const int active = clock.minutes() < eye_until ? eye_rank : -1;
    const bool hired =
        std::ranges::any_of(hirelings, [](const auto& h) { return h.benefit.wizard_eye; });
    return hired ? std::max(active, 1) : active;
}

std::string GameSession::settle_rewards() {
    std::string message;
    if (!script_state.awards.contains(62)) {
        bool complete = true;
        for (int note = 79; note <= 93; ++note)
            complete &= script_state.autonotes.contains(note);
        if (complete) {
            script_state.awards.insert(62);
            message = "The fifteen fragments align: the obelisk puzzle is solved";
        }
    }
    auto& rank = session.progress.arena_rank;
    if (rank >= 0 && rank <= 3 && map_memory_key(session.file_name) == "zarena.blv" &&
        !battle.anything_alive()) {
        constexpr std::array<int, 4> kPurses{250, 500, 1000, 2000};
        const int purse = kPurses[static_cast<std::size_t>(rank)];
        gold += purse;
        script_state.awards.insert(84 + rank);
        ++script_state.variables[240 + rank];
        message =
            "Victory!  The purse is " + std::to_string(purse) + " gold. The heralds record it";
        rank = -1;
    }
    return message;
}

SaveState GameSession::snapshot() const {
    game::SaveState state;
    state.map_file = session.file_name;
    state.x = camera.position.x;
    state.y = camera.position.y;
    state.z = camera.position.z;
    state.yaw = camera.yaw;
    state.pitch = camera.pitch;
    state.minutes = clock.minutes();
    state.gold = gold;
    state.bank_gold = bank_gold;
    state.food = party_food;
    for (const auto& h : hirelings) {
        state.hired.push_back({h.npc_id, h.profession_id, h.name});
    }
    state.wage_day = next_wage_day;
    state.awards.assign(script_state.awards.begin(), script_state.awards.end());
    state.visited_towns = visited_towns;
    state.fly_until = fly_until;
    state.reputation = reputation;
    state.deaths = party_deaths;
    state.prison_terms = prison_terms;
    state.torch_until = torch_until;
    state.readied = readied;
    state.quick = quick;
    state.turn_based = turn_based;
    state.hourglass_turn = hourglass_turn;
    state.eye_until = eye_until;
    state.eye_rank = eye_rank;
    for (const auto& beacon : beacons) {
        state.beacons.push_back({beacon.map, beacon.at.x, beacon.at.y, beacon.at.z, beacon.until});
    }
    state.script_items = script_item_state;
    state.bits = script_state.bits;
    state.resolved_quests = script_state.resolved_quests;
    state.disabled_events = script_state.disabled_events;
    state.faces = face_changes;
    state.decorations = decoration_changes;
    state.variables = script_state.variables;
    state.npc_topics = script_state.npc_topics;
    state.npc_places = script_state.npc_places;
    state.autonotes = script_state.autonotes;
    state.world_gate = script_state.world_gate;
    state.pictures = picture_changes;
    state.group_flags = script_state.group_flags;
    state.slot_flags = script_state.slot_flags;
    // The maps the party has been away from, plus the one
    // underfoot: a save should find a cleared dungeon cleared.
    state.remembered = game::save_map_memories(
        map_memory, session.file_name,
        game::capture_map_memory(session, battle, opened_chests, clock.day(), script_loot));
    state.party = party;
    state.party_buffs = party_buffs;
    for (std::size_t i = 0; i < packs.size(); ++i) {
        state.packs[i] = packs[i].items();
    }
    state.opened_chests.assign(opened_chests.begin(), opened_chests.end());
    for (const auto& door : session.doors) {
        if (door.open) {
            state.open_doors.push_back(door.id);
        }
    }
    state.hours_awake = hours_awake;
    state.portal_used_day = portal_used_day;
    state.bounty_month_paid = bounty_month_paid;
    if (kill_month == clock.day() / 28)
        state.kills_this_month = kills_this_month;
    state.arena_seed = arena_random.state();
    state.misc_seed = misc_random.state();
    state.event_seed = script_state.luck;
    state.script_timers = script_state.timers;
    state.character_bits = script_state.character_bits;
    state.greeted_npcs = greeted_npcs;
    return state;
}

void GameSession::apply_party(const SaveState& pending_load,
                              const data::NpcProfessionTable& professions) {
    camera.position = {pending_load.x, pending_load.y, pending_load.z};
    camera.yaw = pending_load.yaw;
    camera.pitch = pending_load.pitch;
    clock = game::GameClock{pending_load.minutes};
    initialize_timers();
    hours_awake = pending_load.hours_awake;
    portal_used_day = pending_load.portal_used_day;
    bounty_month_paid = pending_load.bounty_month_paid;
    kills_this_month = pending_load.kills_this_month;
    arena_random = Mm6Random{pending_load.arena_seed};
    misc_random = Mm6Random{pending_load.misc_seed};
    script_state = {};
    script_state.luck = pending_load.event_seed;
    script_state.timers = pending_load.script_timers;
    script_state.character_bits = pending_load.character_bits;
    greeted_npcs = pending_load.greeted_npcs;
    party_recovery = 0;
    pending_round = false;
    striker = 0;
    gold = pending_load.gold;
    bank_gold = pending_load.bank_gold;
    party_food = pending_load.food;
    hirelings.clear();
    for (const auto& h : pending_load.hired) {
        const auto* row = professions.at(h.profession_id);
        if (row == nullptr) {
            continue;
        }
        game::Hireling hire;
        hire.npc_id = h.npc_id;
        hire.name = h.name;
        hire.profession_id = h.profession_id;
        hire.profession = data::cp1252_to_utf8(row->name);
        hire.weekly_cost = row->hire_cost;
        hire.benefit = game::parse_benefit(row->party_benefit);
        hirelings.push_back(std::move(hire));
    }
    next_wage_day = pending_load.wage_day > 0 ? pending_load.wage_day : clock.day() + 7;
    last_hire_day = clock.day();
    script_state.awards = std::set<int>(pending_load.awards.begin(), pending_load.awards.end());
    promoted_awards = script_state.awards;
    visited_towns = pending_load.visited_towns;
    fly_until = pending_load.fly_until;
    reputation = pending_load.reputation;
    party_deaths = pending_load.deaths;
    prison_terms = pending_load.prison_terms;
    torch_until = pending_load.torch_until;
    readied = pending_load.readied;
    quick = pending_load.quick;
    turn_based = pending_load.turn_based;
    hourglass_turn = pending_load.hourglass_turn;
    eye_until = pending_load.eye_until;
    eye_rank = pending_load.eye_rank;
    beacons.clear();
    for (const auto& beacon : pending_load.beacons) {
        beacons.push_back({beacon.map, {beacon.x, beacon.y, beacon.z}, beacon.until});
    }

    script_item_state = pending_load.script_items;
    script_state.bits = pending_load.bits;
    script_state.resolved_quests = pending_load.resolved_quests;
    script_state.disabled_events = pending_load.disabled_events;
    face_changes = pending_load.faces;
    game::restore_script_faces(session, face_changes);
    picture_changes = pending_load.pictures;
    game::restore_script_pictures(session, picture_changes);
    decoration_changes = pending_load.decorations;
    game::restore_script_decorations(session, decoration_changes);

    script_state.variables = pending_load.variables;
    script_state.npc_topics = pending_load.npc_topics;
    script_state.npc_places = pending_load.npc_places;
    script_state.autonotes = pending_load.autonotes;
    script_state.world_gate = pending_load.world_gate;
    script_state.group_flags = pending_load.group_flags;
    script_state.slot_flags = pending_load.slot_flags;
    party = pending_load.party;
    party_buffs = pending_load.party_buffs;
    for (std::size_t i = 0; i < packs.size(); ++i) {
        party[i].quick_spell = quick[i];
        packs[i].clear();
        for (const auto& item : pending_load.packs[i]) {
            (void)packs[i].place(item);
        }
    }
    opened_chests =
        std::set<int>(pending_load.opened_chests.begin(), pending_load.opened_chests.end());
    // The save's open list is the whole door state, so first shut
    // everything, including doors whose map attributes start them open.
    bool doors_moved = false;
    for (auto& door : session.doors) {
        door.open = false;
        door.progress = 0.0f;
        world::stand_door(session, door);
        doors_moved = true;
    }
    for (const std::uint32_t id : pending_load.open_doors) {
        for (auto& door : session.doors) {
            if (door.id == id) {
                door.open = true;
                door.progress = 1.0f;
                world::stand_door(session, door);
                break;
            }
        }
    }
    if (doors_moved) {
        world::rebuild_indoor_collision(session);
    }
}

}  // namespace starhaven::game
