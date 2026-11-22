#ifndef STARHAVEN_GAME_SCRIPT_OBJECT_EFFECTS_HPP
#define STARHAVEN_GAME_SCRIPT_OBJECT_EFFECTS_HPP

#include "game/launches.hpp"
#include "game/party.hpp"
#include "game/script_loot.hpp"
#include "game/temporary_objects.hpp"

#include <array>
#include <optional>

namespace starhaven::game {

class Battle;

// ID 1000 party contact writes target type 4, the shared party body. It does
// not store a character index. The source-zero area consumer returns without
// changing hit points for every shipped opcode-34 id.
[[nodiscard]] inline std::optional<int> event_object_party_member(std::uint16_t) noexcept {
    return std::nullopt;
}

inline void apply_event_object_party_contact(const TemporaryObjectStep& step,
                                             std::array<Character, 4>& party) noexcept {
    if (step.party_contacts == 0) {
        return;
    }
    (void)party;
}

// Live opcode-34 application seam. Persistent loot owns the shared per-map
// random sequence. Temporary effects are session-local, like other launches:
// clear them only after successfully preparing a map (including save load).
class ScriptObjectEffects {
public:
    [[nodiscard]] LootSpawnResult spawn(const world::ObjectSpawnRequest& request,
                                        const world::MapSession& session,
                                        const data::ItemStatsTable& items, ScriptLootState& loot);
    [[nodiscard]] TemporaryObjectStep advance(double seconds, const world::MapSession& session);
    [[nodiscard]] TemporaryObjectStep advance(double seconds, const world::MapSession& session,
                                              Battle& battle,
                                              const data::MonsterStatsTable& monsters,
                                              ScriptLootState& loot,
                                              std::optional<render::Vec3> party_eye = std::nullopt);
    [[nodiscard]] std::vector<ActiveLaunch> sprites(const world::SpriteFrameTable& frames) const;
    [[nodiscard]] std::span<const ObjectTrailParticle> trail_particles() const noexcept {
        return temporary_.trail_particles();
    }
    [[nodiscard]] std::size_t active_count() const noexcept { return temporary_.active_count(); }
    void clear() noexcept;

private:
    [[nodiscard]] std::uint32_t elapsed_ticks(double seconds);
    TemporaryObjects temporary_;
    double tick_remainder_ = 0;
};

}  // namespace starhaven::game
#endif
