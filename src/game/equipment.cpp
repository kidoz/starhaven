#include "game/equipment.hpp"

#include <utility>

namespace starhaven::game {

bool equip(Character& who, Pack& pack, Slot slot, int x, int y, int old_width, int old_height,
           const EnchantPower& off, const EnchantPower& on, int initial_charges) {
    const auto index = static_cast<std::size_t>(slot);
    const auto* carried = pack.at(x, y);
    if (carried == nullptr || index >= kSlotCount)
        return false;
    Pack next = pack;
    next.remove(x, y);
    const int worn = who.equipped[index];
    if (worn > 0 && !next.add(worn, old_width, old_height, true, who.worn_standard[index],
                              who.worn_strength[index], who.worn_special[index],
                              who.worn_charges[index], who.equipped_broken[index], true))
        return false;
    who.max_hit_points -= off.hit_points;
    who.hit_points = std::min(who.hit_points, who.max_hit_points) + on.hit_points;
    who.max_hit_points += on.hit_points;
    who.max_spell_points -= off.spell_points;
    who.spell_points = std::min(who.spell_points, who.max_spell_points) + on.spell_points;
    who.max_spell_points += on.spell_points;
    who.equipped[index] = carried->item_id;
    who.equipped_broken[index] = carried->broken;
    who.worn_standard[index] = carried->standard_bonus;
    who.worn_strength[index] = carried->standard_strength;
    who.worn_special[index] = carried->special_bonus;
    who.worn_charges[index] =
        carried->charges_initialized || carried->charges > 0 ? carried->charges : initial_charges;
    pack = std::move(next);
    return true;
}

}  // namespace starhaven::game
