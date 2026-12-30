#ifndef STARHAVEN_GAME_NEW_GAME_HPP
#define STARHAVEN_GAME_NEW_GAME_HPP

#include <array>
#include <numbers>

#include "game/party.hpp"
#include "game/save.hpp"

namespace starhaven::assets {
class AssetCache;
}
namespace starhaven::data {
class InterfaceStrings;
class ItemStatsTable;
}  // namespace starhaven::data
namespace starhaven::game {

struct PartyDraft {
    std::array<Character, 4> members;
    [[nodiscard]] int remaining() const;
    [[nodiscard]] bool ready() const;
    bool adjust(std::size_t member, std::size_t attribute, int delta);
    bool change_class(std::size_t member, std::size_t family);
    bool toggle_skill(std::size_t member, int skill);
};

[[nodiscard]] PartyDraft starting_draft(const data::InterfaceStrings& words, bool preset = true);
[[nodiscard]] bool start_campaign(const PartyDraft& draft, bool seed_quest,
                                  const data::ItemStatsTable& items, assets::AssetCache& cache,
                                  SaveState& out);

// Facing is counterclockwise from east. Renderer yaw zero faces south.
// Saved games already store renderer yaw in radians.
[[nodiscard]] constexpr float yaw_from_facing(int facing) noexcept {
    return (0.5f + 2.0f * static_cast<float>(facing) / kFacingTurn) * std::numbers::pi_v<float>;
}

// Party initializer, MM6 1.2 at 0x485f92.
inline constexpr int kStartingFood = 7;

// Whether a shaped party may open the world: every member named, classed
// from the starting six, faced, rolled, and standing at full vitality.
[[nodiscard]] bool party_ready(const std::array<Character, 4>& party) noexcept;

// Build one fresh campaign as the same `SaveState` a save file carries, so
// the loading boundary cannot tell a new game from a loaded one: the traced
// New Sorpigal spawn, the purse and a week of food, and — when asked — the
// opening quest's letter and its lit bit. On an incomplete party `out` is
// untouched and false comes back.
[[nodiscard]] bool make_new_game_state(const std::array<Character, 4>& party,
                                       bool seed_opening_quest, SaveState& out);

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_NEW_GAME_HPP
