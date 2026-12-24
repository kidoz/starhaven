#ifndef STARHAVEN_GAME_EQUIPMENT_HPP
#define STARHAVEN_GAME_EQUIPMENT_HPP
#include "game/enchant.hpp"
#include "game/inventory.hpp"

namespace starhaven::game {

// The caller resolves the slot, icon dimensions and table bonuses. No item
// or stat changes hands unless the displaced item fits.
[[nodiscard]] bool equip(Character& who, Pack& pack, Slot slot, int x, int y, int old_width,
                         int old_height, const EnchantPower& off, const EnchantPower& on,
                         int initial_charges = 0);
// Removing a worn item preserves its exact bonuses, remaining charges and condition.
[[nodiscard]] bool unequip(Character& who, Pack& pack, Slot slot, int width, int height,
                           const EnchantPower& off);
}  // namespace starhaven::game
#endif
