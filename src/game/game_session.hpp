#ifndef STARHAVEN_GAME_GAME_SESSION_HPP
#define STARHAVEN_GAME_GAME_SESSION_HPP
#include "core/data/npc_stats.hpp"
#include "core/render/scene.hpp"
#include "game/clock.hpp"
#include "game/combat.hpp"
#include "game/hire.hpp"
#include "game/map_memory.hpp"
#include "game/monster_ai.hpp"
#include "game/new_game.hpp"
#include "game/party_event.hpp"
#include "game/rest.hpp"
#include "game/script_object_effects.hpp"
#include "game/script_walk.hpp"
#include "game/shop.hpp"
#include "game/simulation.hpp"

namespace starhaven::game {
struct TrapResult {
    std::array<bool, 4> dodged{};
    std::string message;
};

struct StrikeResult {
    std::optional<std::size_t> member;
    std::string message;
};

struct TravelCost {
    int fare = 0;
    int days = 0;
};

// One owner for mutable world and party state. Views and input bindings never
// own copies of campaign data. A SaveState is a detached, versioned snapshot.
struct GameSession {
    render::Camera camera;
    world::MapSession session;
    struct Beacon {
        std::string map;
        render::Vec3 at{};
        std::int64_t until = 0;
    };
    std::array<Character, 4> party{};
    PartyBuffs party_buffs;
    std::array<Pack, 4> packs;
    int gold = kStartingGold;
    int bank_gold = 0;
    int party_food = kStartingFood;
    std::vector<Hireling> hirelings;
    std::int64_t next_wage_day = 7;
    std::set<int> promoted_awards;
    std::array<int, 4> readied{};
    std::array<int, 4> quick{};
    std::int64_t fly_until = 0;
    std::int64_t torch_until = 0;
    std::int64_t eye_until = 0;
    int eye_rank = 0;
    std::vector<Beacon> beacons;
    std::vector<std::string> visited_towns;
    std::int64_t portal_used_day = -1;
    int reputation = 0;
    int party_deaths = 0;
    int prison_terms = 0;
    std::set<int> greeted_npcs;
    GameClock clock;
    int hours_awake = 0;
    std::int64_t fatigue_hour = 0;
    std::int64_t last_poison_hour = 0;
    std::int64_t last_hire_day = 0;
    Mm6Random arena_random{20260730};
    Mm6Random misc_random{0xA1C4E317u};
    std::set<int> kills_this_month;
    std::int64_t bounty_month_paid = -1;
    WalkState script_state;
    ScriptItemState script_item_state;
    FaceChanges face_changes;
    PictureChanges picture_changes;
    DecorationChanges decoration_changes;
    MapMemories map_memory;
    std::set<int> opened_chests;
    ScriptLootState script_loot;
    Mob mob;
    Battle battle;
    std::vector<world::MonsterAnimation> shown_kind;
    float party_recovery = 0.0f;
    bool pending_round = false;
    bool turn_based = false;
    int hourglass_turn = 0;
    int striker = 0;
    float fall_speed = 0.0f;
    std::vector<ActiveLaunch> launches;
    ScriptObjectEffects script_object_effects;

    std::int64_t kill_month = 0;
    [[nodiscard]] SaveState snapshot() const;
    void apply_party(const SaveState& pending_load, const data::NpcProfessionTable& professions);
    void initialize_timers();
    void update_month();
    // -1 hidden, 0 actors, 1 also treasure, 2 also points of interest.
    [[nodiscard]] int map_eye_rank() const;
    // Apply the shared party effect after the caller validates the cast.
    [[nodiscard]] bool apply_sight_spell(int spell_id, int points, int rank);
    // In turn mode a strike during recovery spends one round waiting.
    [[nodiscard]] bool prepare_strike();
    [[nodiscard]] bool wait_turn();
    [[nodiscard]] TrapResult resolve_trap(int chest);
    // Call after prepare_strike admits the action.
    [[nodiscard]] StrikeResult strike(const data::MonsterStatsTable& monster_stats,
                                      const data::ItemStatsTable& item_stats,
                                      const data::RandomItemTable& random_items,
                                      const data::StandardBonusTable& standard_bonuses,
                                      const data::SpecialBonusTable& special_bonuses,
                                      const data::DescriptionTable& skill_table,
                                      std::optional<render::Vec3> aim = std::nullopt);
    void arrive_at(const world::MapTravel& travel);
    [[nodiscard]] bool apply_doors(const WalkOutcome& outcome);
    [[nodiscard]] bool recover_from_defeat();
    void arrive_at_refuge();
    [[nodiscard]] RestResult camp();
    [[nodiscard]] std::string tavern_service(const data::BuildingStatsEntry& shop, int choice,
                                             const data::NpcNewsTable& news);
    void credit_kill(int monster_id);
    [[nodiscard]] std::optional<std::uint16_t> council_event(int room) const;
    [[nodiscard]] bool claim_chest(int chest, const data::RandomItemTable& random_items,
                                   const data::ItemStatsTable& items,
                                   const data::StandardBonusTable& standard,
                                   const data::SpecialBonusTable& special);
    [[nodiscard]] bool has_item(int item_id) const;
    [[nodiscard]] int audience(int building_id);
    [[nodiscard]] int survey_stable(int building_id);
    [[nodiscard]] std::vector<world::SessionNpc> occupants(int building_id) const;
    [[nodiscard]] bool won() const;
    [[nodiscard]] WalkOutcome interact(const world::MapScript& global_script,
                                       ScriptContinuation& request, int selected,
                                       const data::ItemStatsTable& items,
                                       ScriptItemGenerator* generator = nullptr);
    void arrive_at_start();
    [[nodiscard]] std::string defeat_destination() const;
    void tick_conditions();
    [[nodiscard]] std::string update_hirelings();
    [[nodiscard]] bool refill_if_due(const data::MonsterStatsTable& monster_stats,
                                     assets::AssetCache& cache);
    // Predict movement without consuming a tick or moving the actors.
    void step_camera(render::Camera& view, float& velocity, const MoveInput& in, bool fly) const;
    [[nodiscard]] SimulationResult advance(const MoveInput& in, bool fly,
                                           const data::MonsterStatsTable& monster_stats,
                                           const data::SpellStatsTable& spell_stats);
    [[nodiscard]] std::string settle_rewards();

    // A non-null snapshot replaces the campaign's map memories on success.
    [[nodiscard]] bool enter_map(world::MapSession&& next, const data::MonsterStatsTable& monsters,
                                 const data::ItemStatsTable& items, assets::AssetCache& cache,
                                 MapMemories* snapshot_maps = nullptr, TravelCost cost = {});

private:
    [[nodiscard]] RestResult sleep_party(bool disturbed, int cost);
};
}  // namespace starhaven::game
#endif
