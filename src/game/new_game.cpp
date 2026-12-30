#include "game/new_game.hpp"

#include <algorithm>
#include <ranges>
#include <string>

#include "core/data/interface_strings.hpp"
#include "core/data/item_generation.hpp"
#include "core/random.hpp"
#include "game/clock.hpp"
#include "game/inventory.hpp"
#include "game/player.hpp"  // kEyeHeight, the camera's height over the feet
#include "game/shop.hpp"    // kStartingGold

namespace starhaven::game {
namespace {

[[nodiscard]] bool member_ready(const Character& who) noexcept {
    if (who.name.empty() || who.face < 0 || who.face >= kFaceCount) {
        return false;
    }
    if (std::ranges::find(kBaseClasses, who.class_name) == kBaseClasses.end()) {
        return false;
    }
    for (std::size_t a = 0; a < kAttributeCount; ++a) {
        if (who.attributes[a] < 1) {
            return false;
        }
    }
    if (who.max_hit_points < 1 || who.hit_points < 1 || who.hit_points > who.max_hit_points) {
        return false;
    }
    if (who.spell_points < 0 || who.spell_points > who.max_spell_points) {
        return false;
    }
    // A caster begins with points to spend; a non-caster has none at all.
    if (casts_spells(who.class_name) != (who.max_spell_points >= 1)) {
        return false;
    }
    return true;
}

// Attribute rows in base-class order at 0x4c2668 in 1.2.
constexpr std::array<std::array<int, kAttributeCount>, 6> kBaseStats{
    {
        {14, 7, 7, 14, 11, 11, 9},
        {7, 9, 14, 11, 11, 7, 14},
        {7, 14, 9, 11, 7, 14, 11},
        {14, 7, 14, 11, 11, 9, 7},
        {9, 14, 7, 11, 14, 11, 7},
        {7, 14, 14, 11, 7, 11, 9},
    },
};

const auto& base_stats(const Character& who) {
    return kBaseStats[static_cast<std::size_t>(class_family_of(who.class_name))];
}

// Skill-indexed starter gear IDs observed in the preset switch at 0x485ec0
// and the editor switch at 0x452b4c. Zero means the skill grants no gear.
[[nodiscard]] int starter_gear_item(int skill) noexcept {
    switch (skill) {
    case 0:
        return 61;  // Staff
    case 1:
        return 1;  // Longsword
    case 2:
        return 15;  // Dagger
    case 3:
        return 23;  // Hand Axe
    case 4:
        return 31;  // Spear
    case 5:
        return 47;  // Crossbow
    case 6:
        return 50;  // Mace
    case 8:
        return 84;  // Wooden Shield
    case 9:
        return 66;  // Leather Armor
    case 10:
        return 71;  // Chain Mail
    case 11:
        return 76;  // Plate Armor
    default:
        return 0;
    }
}

[[nodiscard]] bool grants_potion_bundle(int skill) noexcept {
    switch (skill) {
    case 21:  // Identify
    case 23:  // Repair
    case 25:  // Meditation
    case 26:  // Perception
    case 27:  // Diplomacy
    case 29:  // Disarm Traps
    case 30:  // Learning
        return true;
    default:
        return false;
    }
}
}  // namespace

int PartyDraft::remaining() const {
    int points = 50;
    for (const auto& who : members) {
        const auto& base = base_stats(who);
        for (std::size_t a = 0; a < base.size(); ++a)
            points -= who.attributes[a] - base[a];
    }
    return points;
}

bool PartyDraft::ready() const {
    if (!party_ready(members) || remaining() != 0)
        return false;
    for (const auto& who : members) {
        const auto& base = base_stats(who);
        for (std::size_t a = 0; a < base.size(); ++a)
            if (who.attributes[a] < base[a] - 2 || who.attributes[a] > 25)
                return false;
        if (who.skills.size() != kStartingSkillsRequired ||
            who.name.find_first_not_of(' ') == std::string::npos)
            return false;
        int granted = 0;
        for (const auto& [name, rank] : who.skills) {
            const auto access = class_skill_access(class_id(who.class_name), skill_id(name));
            if (rank != 1 || (access != SkillAccess::Granted && access != SkillAccess::Offered))
                return false;
            if (access == SkillAccess::Granted)
                ++granted;
        }
        if (granted != 2)
            return false;
    }
    return true;
}

bool PartyDraft::adjust(std::size_t member, std::size_t attribute, int delta) {
    if (member >= members.size() || attribute >= kAttributeCount || (delta != 1 && delta != -1))
        return false;
    auto& who = members[member];
    auto& stat = who.attributes[attribute];
    if (stat + delta < base_stats(who)[attribute] - 2 || stat + delta > 25 ||
        (delta > 0 && remaining() <= 0))
        return false;
    stat += delta;
    auto skills = std::move(who.skills);
    derive_start(who);
    who.known_spells.clear();
    who.skills = std::move(skills);
    return true;
}

bool PartyDraft::change_class(std::size_t member, std::size_t family) {
    if (member >= members.size() || family >= kBaseClasses.size())
        return false;
    auto& who = members[member];
    if (who.class_name == kBaseClasses[family])
        return true;
    // A class change cancels all edits to this member, including refunds
    // already spent on other seats. Allow reductions to settle any deficit.
    who.attributes = kBaseStats[family];
    who.class_name = kBaseClasses[family];
    derive_start(who);
    who.known_spells.clear();
    return true;
}

bool PartyDraft::toggle_skill(std::size_t member, int skill) {
    if (member >= members.size())
        return false;
    auto& who = members[member];
    if (class_skill_access(class_id(who.class_name), skill) != SkillAccess::Offered)
        return false;
    const std::string name(kSkillNames[static_cast<std::size_t>(skill)]);
    if (who.skills.erase(name) != 0)
        return true;
    if (who.skills.size() >= kStartingSkillsRequired)
        return false;
    who.skills[name] = 1;
    return true;
}

PartyDraft starting_draft(const data::InterfaceStrings& words, bool preset) {
    // MM6 1.2 initializes faces and classes separately from the Quick Start
    // allocations. Store attributes in display order (Accuracy before Speed).
    struct Seat {
        int face;
        std::size_t family;
        std::array<int, kAttributeCount> stats;
        std::array<int, 2> electives;
    };
    constexpr std::array<Seat, 4> kSeats{
        {
            {0, 3, {17, 5, 15, 15, 15, 13, 6}, {8, 10}},
            {11, 4, {14, 15, 5, 15, 17, 13, 6}, {3, 26}},
            {9, 1, {11, 7, 17, 15, 13, 11, 12}, {17, 25}},
            {7, 2, {11, 17, 7, 15, 13, 13, 9}, {14, 25}},
        },
    };
    PartyDraft draft;
    for (std::size_t m = 0; m < kSeats.size(); ++m) {
        const auto& seat = kSeats[m];
        auto& who = draft.members[m];
        who.name = words.at(506 + static_cast<int>(m));
        who.face = seat.face;
        who.class_name = kBaseClasses[seat.family];
        who.attributes = preset ? seat.stats : kBaseStats[seat.family];
        derive_start(who);
        who.known_spells.clear();
        if (preset)
            for (const int skill : seat.electives)
                draft.toggle_skill(m, skill);
    }
    return draft;
}

bool start_campaign(const PartyDraft& draft, bool seed_quest, const data::ItemStatsTable& items,
                    const StarterGenerationTables& generation, assets::AssetCache& cache,
                    SaveState& out, bool quick_start, std::uint32_t herb_seed) {
    SaveState state;
    if (!draft.ready() || !make_new_game_state(draft.members, seed_quest, state))
        return false;
    const auto row_for = [&items](int item_id) -> const data::ItemStatsEntry* {
        const auto* row = items.at(static_cast<std::size_t>(item_id));
        return row != nullptr && row->id == item_id && !row->picture.empty() ? row : nullptr;
    };
    const auto add_to_pack = [&](Pack& pack, int item_id, int standard = 0, int strength = 0,
                                 int special = 0, int charges = 0) {
        const auto* row = row_for(item_id);
        if (row == nullptr)
            return false;
        const auto& art = cache.icon(row->picture);
        return pack.add(item_id, std::max(1, cells_across(art.width())),
                        std::max(1, cells_across(art.height())), true, standard, strength, special,
                        charges);
    };
    const auto equip_direct = [&](Character& who, Pack& pack, int item_id) {
        const auto* row = row_for(item_id);
        if (row == nullptr)
            return false;
        const Slot slot = slot_for(row->equip_type);
        if (slot == Slot::Count)
            return false;
        const auto index = static_cast<std::size_t>(slot);
        if (who.equipped[index] > 0 && !add_to_pack(pack, who.equipped[index]))
            return false;
        who.equipped[index] = item_id;
        who.equipped_broken[index] = false;
        who.worn_standard[index] = 0;
        who.worn_strength[index] = 0;
        who.worn_special[index] = 0;
        who.worn_charges[index] = 0;
        return true;
    };

    Mm6Random random{herb_seed};
    data::ArtifactGenerationState artifacts;
    for (std::size_t m = 0; m < state.party.size(); ++m) {
        Character& who = state.party[m];
        Pack pack;
        // newItemGen(out=slot 0, type=40 RingCategory, level=2) at 0x4857d3 and
        // 0x4528bd runs before the skill grants; all starting items end identified.
        data::GeneratedItem ring;
        if (data::generate_random_item(generation.random_items, items, generation.standard_bonuses,
                                       generation.special_bonuses, 2,
                                       data::ItemGenerationType::RingCategory, random, artifacts,
                                       ring) != data::ItemGenerationError::None)
            return false;
        if (!add_to_pack(pack, ring.item_id, ring.standard_bonus, ring.standard_bonus_strength,
                         ring.special_bonus, ring.charges))
            return false;
        if (!quick_start && !equip_direct(who, pack, 58))
            return false;
        for (std::size_t s = 0; s < kSkillNames.size(); ++s) {
            const int skill = static_cast<int>(s);
            const std::string name(kSkillNames[s]);
            const auto it = who.skills.find(name);
            if (it == who.skills.end() || it->second < 1)
                continue;
            if (const int gear = starter_gear_item(skill); gear != 0) {
                const bool ok =
                    quick_start ? equip_direct(who, pack, gear) : add_to_pack(pack, gear);
                if (!ok)
                    return false;
            } else if (skill >= 12 && skill <= 18) {
                who.known_spells.insert(1 + 11 * (skill - 12));
                if (!add_to_pack(pack, 301 + 11 * (skill - 12)))
                    return false;
            } else if (grants_potion_bundle(skill)) {
                if (!add_to_pack(pack, 163))
                    return false;
                const int herb = 160 + random.next() % 3;
                if (!add_to_pack(pack, herb))
                    return false;
            }
        }
        if (m == 0 && seed_quest && !add_to_pack(pack, 505))
            return false;
        state.packs[m] = pack.items();
    }
    state.misc_seed = random.state();
    out = std::move(state);
    return true;
}

bool party_ready(const std::array<Character, 4>& party) noexcept {
    return std::ranges::all_of(party, [](const Character& who) { return member_ready(who); });
}

bool make_new_game_state(const std::array<Character, 4>& party, bool seed_opening_quest,
                         SaveState& out) {
    if (!party_ready(party)) {
        return false;
    }
    SaveState fresh;
    fresh.map_file = std::string(kNewGameMap);
    // The traced start (see src/game/party.hpp): the game's x and y are this
    // engine's x and z, its z is the height, and the facing is 512 of 2048
    // to the turn. A save carries the camera, so the eyes ride over the feet.
    fresh.x = kNewGameX;
    fresh.y = kNewGameHeight + kEyeHeight;
    fresh.z = kNewGameZ;
    fresh.yaw = yaw_from_facing(kNewGameFacing);
    fresh.pitch = 0.0f;
    fresh.minutes = kStartMinute;
    fresh.gold = kStartingGold;
    fresh.food = kStartingFood;
    if (seed_opening_quest) {
        // Bit 81's designers' note reads "Set when the party starts", and its
        // journal line is "Show Sulman's letter to Andover Potbello" — so the
        // opening party holds The Letter (item 505) with the bit lit.
        fresh.bits.insert(81);
        Pack pack;
        (void)pack.add(505, 2, 2);  // The Letter, at its scroll art's size
        fresh.packs[0] = pack.items();
    }
    fresh.party = party;
    out = std::move(fresh);
    return true;
}

}  // namespace starhaven::game
