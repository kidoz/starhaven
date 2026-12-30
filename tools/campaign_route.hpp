#ifndef STARHAVEN_TOOLS_CAMPAIGN_ROUTE_HPP
#define STARHAVEN_TOOLS_CAMPAIGN_ROUTE_HPP

#include <cstdint>
#include <span>

#include "game/game_session.hpp"

namespace starhaven::campaign {
struct Target {
    render::Vec3 at;
    std::uint16_t event = 0;
    std::size_t actor = game::kNoActor;
};

// Plan against the current geometry, then replay forward input in real time.
// Only the view angles can be set directly. No position or party state edits.
[[nodiscard]] int approach(game::GameSession& live, std::span<const Target> targets,
                           const data::MonsterStatsTable& monsters,
                           const data::SpellStatsTable& spells);
}  // namespace starhaven::campaign
#endif
