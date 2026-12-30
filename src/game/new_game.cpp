#include "game/new_game.hpp"

#include <ranges>

#include "core/data/interface_strings.hpp"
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

// Prefer the first ordinary item of the requested type in the installed
// table. Schools get a book to study. Exact starting rolls are unverified.
const data::ItemStatsEntry* starter(const data::ItemStatsTable& items, int skill) {
    for (const auto& row : items.entries()) {
        if (row.id <= 0 || row.picture.empty() || row.material == "Artifact" ||
            row.material == "Relic")
            continue;
        if (skill < 12 && static_cast<int>(row.skill_type) == skill + 1)
            return &row;
        if (skill >= 12 && row.equip_type == data::ItemEquipType::Book &&
            data::scroll_spell_of(row.modifier_1) == (skill - 12) * 11 + 1)
            return &row;
    }
    return nullptr;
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
                    assets::AssetCache& cache, SaveState& out) {
    SaveState state;
    if (!draft.ready() || !make_new_game_state(draft.members, seed_quest, state))
        return false;
    for (std::size_t m = 0; m < state.party.size(); ++m) {
        Pack pack;
        for (const auto& item : state.packs[m])
            if (!pack.place(item))
                return false;
        for (const auto& [name, rank] : state.party[m].skills) {
            const int id = skill_id(name);
            if (id < 0 || id > 18)
                continue;
            const auto* row = starter(items, id);
            if (row == nullptr)
                return false;
            const auto& art = cache.icon(row->picture);
            if (!pack.add(row->id, std::max(1, cells_across(art.width())),
                          std::max(1, cells_across(art.height()))))
                return false;
        }
        state.packs[m] = pack.items();
    }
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
