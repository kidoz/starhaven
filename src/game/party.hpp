#ifndef STARHAVEN_GAME_PARTY_HPP
#define STARHAVEN_GAME_PARTY_HPP

// The four people the game is about.
//
// Almost everything shown on a character sheet is in the design tables: the
// field names and their order are `stats.txt`'s rows, the class descriptions
// are `Class.txt`, the skills are `SkillDes.txt`, the interface's words are
// `GLOBAL.TXT`, and the given names are `npcnames.txt`. What is **not** in any
// table is what a character starts with — the original keeps that in its
// executable — so the numbers below are this engine's, and are marked where
// they are defined.

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/data/item_stats.hpp"
#include "core/data/monster_stats.hpp"
#include "core/data/name_table.hpp"
#include "core/data/spell_stats.hpp"
#include "core/random.hpp"
#include "game/buffs.hpp"
#include "game/conditions.hpp"
#include "game/skills.hpp"

namespace starhaven::game {

// The seven numbers a character is made of, in the order `stats.txt` lists
// them. `observed`
enum class Attribute : std::uint8_t {
    Might,
    Intellect,
    Personality,
    Endurance,
    Accuracy,
    Speed,
    Luck,
    Count,
};

inline constexpr std::size_t kAttributeCount = static_cast<std::size_t>(Attribute::Count);

// The twelve portrait families in `icons.lod`: eight male, then four female.
// Each has 53 frames of 59x79 pixels. `observed`
inline constexpr int kFaceCount = 12;
inline constexpr int kMaleFaceCount = 8;
inline constexpr int kPortraitFrameCount = 53;

// The archive entry for one face and frame: face 0 frame 1 is "MaleA01".
// Frames are numbered from 1, and frame 1 is the neutral one this engine
// draws; what the other 52 are for is `unknown`.
[[nodiscard]] inline std::string portrait_entry(int face, int frame = 1) {
    if (face < 0 || face >= kFaceCount || frame < 1 || frame > kPortraitFrameCount) {
        return {};
    }
    const bool female = face >= kMaleFaceCount;
    const char letter = static_cast<char>('A' + (female ? face - kMaleFaceCount : face));
    std::string name = female ? "Girl" : "Male";
    name += letter;
    name += static_cast<char>('0' + frame / 10);
    name += static_cast<char>('0' + frame % 10);
    return name;
}

[[nodiscard]] inline bool face_is_female(int face) noexcept {
    return face >= kMaleFaceCount;
}

// The places a character can wear something. `ITEMS.TXT`'s equip type says
// which slot an item belongs in, so the list is the table's, not this
// engine's — the one judgement here is that a two-handed weapon occupies the
// same hand a one-handed one does. `inferred`
enum class Slot : std::uint8_t {
    Weapon,
    Shield,
    Armor,
    Helm,
    Belt,
    Cloak,
    Gauntlets,
    Boots,
    Ring,
    Amulet,
    Count,
};

inline constexpr std::size_t kSlotCount = static_cast<std::size_t>(Slot::Count);

// Which slot an item goes in, or Count when it is not worn at all.
[[nodiscard]] inline Slot slot_for(data::ItemEquipType type) noexcept {
    switch (type) {
    case data::ItemEquipType::Weapon:
    case data::ItemEquipType::TwoHandedWeapon:
    case data::ItemEquipType::Missile:
        return Slot::Weapon;
    case data::ItemEquipType::Wand:
        // "To use this wand, you must equip it as though you were equipping
        // a weapon" — the rows' own instruction.
        return Slot::Weapon;
    case data::ItemEquipType::Shield:
        return Slot::Shield;
    case data::ItemEquipType::Armor:
        return Slot::Armor;
    case data::ItemEquipType::Helm:
        return Slot::Helm;
    case data::ItemEquipType::Belt:
        return Slot::Belt;
    case data::ItemEquipType::Cloak:
        return Slot::Cloak;
    case data::ItemEquipType::Gauntlets:
        return Slot::Gauntlets;
    case data::ItemEquipType::Boots:
        return Slot::Boots;
    case data::ItemEquipType::Ring:
        return Slot::Ring;
    case data::ItemEquipType::Amulet:
        return Slot::Amulet;
    default:
        return Slot::Count;
    }
}

[[nodiscard]] inline std::string_view slot_name(Slot slot) noexcept {
    static constexpr std::array<std::string_view, kSlotCount> kNames{
        "weapon", "shield", "armour", "helm", "belt", "cloak", "gloves", "boots", "ring", "amulet"};
    const auto i = static_cast<std::size_t>(slot);
    return i < kNames.size() ? kNames[i] : std::string_view{};
}

// One character.
struct Character {
    std::string name;
    std::string class_name;  // a heading in Class.txt
    int face = 0;

    int level = 1;
    int experience = 0;
    int age = 18;

    std::array<int, kAttributeCount> attributes{};

    int hit_points = 0;
    int max_hit_points = 0;
    int spell_points = 0;
    int max_spell_points = 0;
    int armor_class = 0;
    // The stored word at `+0x30`: a term the armour class adds beside the
    // gear's and the ladder's, and the only one a script can set — property
    // id 8, the one sitting immediately before the level's id 9. `observed`
    int armor_bonus = 0;
    // The same shape one row down. `+0x1578` and `+0x157a` are stored terms
    // the maximum hit-point and spell-point getters add beside the class
    // table and the ladder, and the two "restore to the maximum" cases of the
    // property setter clear them — which is what a temporary addition to a
    // pool should do when the pool is refilled. `observed`
    int max_hit_point_bonus = 0;
    int max_spell_point_bonus = 0;
    // Four more of the same, one per derived stat, at `+0x1570`, `+0x1572`,
    // `+0x1574` and `+0x1576`. Their getters push ids **15, 16, 19 and 20**
    // and are shaped exactly like the three above. `observed`
    //
    // Which four stats those are is `inferred`: id 15's getter reads Speed's
    // modifier word at `+0x2a`, which is precisely the mixture the attack
    // bonus was traced to use, and id 20's starts from the item at the
    // weapon's own equipment anchor, which suits a damage figure. So: the
    // attack pair and the shot pair, in that order.
    std::array<int, 4> derived_bonus{};

    // The word at `+0x157c`: **the quick spell**, which is `stats.txt`'s own
    // row 12. `0x47fde9` takes it, subtracts two, bounds it at 97 and jumps
    // through a byte selector at `0x47fe78` into a table at `0x47fe70` — a
    // 98-way spell switch — so the field holds a spell id in 2..99. It is
    // written with 33 at `0x47fe46` and tested against 21, the Fly spell, at
    // `0x41a760`. `observed`
    //
    // It is not the same as the readied spell at `+0x152f`: that is what the
    // cast key throws now, this is what stays bound.
    int quick_spell = 0;
    int skill_points = 0;

    // What is worn, as ITEMS.TXT ids; zero means the slot is empty. The
    // parallel arrays carry each piece's rolled enchantment: the standard
    // bonus row and strength, or the special bonus row.
    std::array<int, kSlotCount> equipped{};
    std::array<int, kSlotCount> worn_standard{};
    std::array<int, kSlotCount> worn_strength{};
    std::array<int, kSlotCount> worn_special{};
    std::array<int, kSlotCount> worn_charges{};  // a wand's remaining casts

    // What the worn enchantments add, recomputed by the shell each frame
    // from the bonus tables so nothing double-applies.
    std::array<int, kAttributeCount> gear_attributes{};
    std::array<int, data::kResistanceCount> gear_resistances{};

    // Fire, Electricity, Cold, Poison and Magic, in the order `stats.txt`
    // lists them and `MONSTERS.TXT` carries them. A starting character has
    // none of any. `inferred`
    std::array<int, data::kResistanceCount> resistances{};

    // What fountains and potions lay on top, in the tables' own amounts:
    // temporary attribute points, armour and resistances that last until the
    // party rests (the "until" is this engine's, the amounts the tables'),
    // and named conditions with the sheet's own hours, kept as the minute
    // they wear off.
    // The spells this character has learned from books, as Spells.txt ids.
    std::set<int> known_spells;

    // Skill points held, by SKILLDES.TXT heading. What each grants is the
    // table's own effect line; see src/game/skills.hpp.
    std::map<std::string, int> skills;

    // Possessing spell points alone does not grant training in every school.
    [[nodiscard]] bool can_study(data::SpellSchool school) const {
        const auto skill = skills.find(std::string(school_skill(school)));
        return max_spell_points > 0 && skill != skills.end() &&
               game::skill_points(skill->second) > 0;
    }

    // Poisoned or diseased, at the level the tables name (Poison1..3,
    // Disease1..3); zero is well. What they do over time is this engine's
    // and marked where it ticks. `affliction` is a further condition the
    // monster column named — Asleep, Afraid, Curse — carried by name and
    // shown, its mechanics not yet built.
    int poisoned = 0;
    int diseased = 0;
    std::string affliction;

    // When each landed, in clock minutes: the cures all warn of a "point of
    // no return", so a condition's age is what they check against.
    std::int64_t poisoned_minute = 0;
    std::int64_t diseased_minute = 0;
    std::int64_t affliction_minute = 0;

    // What has been broken on the body, slot by slot: a broken weapon
    // swings as a fist and broken armour counts for nothing.
    std::array<bool, kSlotCount> equipped_broken{};

    std::array<int, kAttributeCount> temp_attributes{};
    std::array<int, data::kResistanceCount> temp_resistances{};
    int temp_armor = 0;
    std::int64_t haste_until = 0;
    // The sixteen slots the executable keeps on every character; see
    // src/game/buffs.hpp for which spell takes which.
    CharacterBuffs buffs;
    std::int64_t bless_until = 0;
    std::int64_t heroism_until = 0;
    std::int64_t stone_skin_until = 0;

    [[nodiscard]] int attribute(Attribute a) const noexcept {
        return attributes[static_cast<std::size_t>(a)] +
               temp_attributes[static_cast<std::size_t>(a)] +
               gear_attributes[static_cast<std::size_t>(a)];
    }

    // The conditions' teeth, by this engine's reading of the tables' words.
    // Dead is past unconscious: a blow that lands on a character already at
    // zero kills them, and only a temple that treats the dead brings them
    // back. Asleep and Paralyze act on nobody's behalf; the afflicted stand
    // there until struck awake, cured, or rested. All `inferred` — the
    // column names the conditions, not their rules.
    [[nodiscard]] bool dead() const noexcept { return affliction == "Dead"; }
    [[nodiscard]] bool can_act() const noexcept {
        return hit_points > 0 && affliction != "Asleep" && affliction != "Paralyze" &&
               affliction != "Paralyzed" && affliction != "Stone" && affliction != "Stoned" &&
               affliction != "Eradicated" && !dead();
    }
    // Afraid keeps their feet but not their nerve: they will not swing.
    // "Affraid" is the table's own spelling.
    [[nodiscard]] bool afraid() const noexcept { return affliction == "Affraid"; }

    // Drop everything that lasts only until a rest, and let the night clear
    // what a night plausibly clears: sleep, fear, drink and weakness. Curse,
    // madness, paralysis and death outlast it. `inferred`
    void rest_expires() noexcept {
        temp_attributes.fill(0);
        temp_resistances.fill(0);
        temp_armor = 0;
        if (affliction == "Asleep" || affliction == "Affraid" || affliction == "Drunk" ||
            affliction == "Weak") {
            affliction.clear();
        }
    }
};

// Which of the 53 portrait frames a condition shows. The numbers were read
// off the sheet itself — frame 8 is the green face, 12 the stone-grey one,
// 33 blacked out, 35 slumped shut-eyed, 36 a corpse, 2 a wince — an
// observation of the shipped art rather than any table, and marked so.
// `inferred` Reproduce with `view_bitmap icons.lod MaleA08 --dump`.
[[nodiscard]] inline int portrait_frame_of(const Character& who, bool wincing) noexcept {
    if (who.dead() || who.affliction == "Eradicated") {
        return 36;
    }
    if (who.affliction == "Stone") {
        return 12;
    }
    if (who.hit_points <= 0) {
        return 33;
    }
    if (who.affliction == "Asleep") {
        return 35;
    }
    if (wincing) {
        return 2;
    }
    if (who.poisoned > 0) {
        return 8;
    }
    return 1;
}

// How an attribute reads on the sheet: MM6 shows a value and the game applies
// a bonus derived from it. **The curve is the executable's own**, found in
// the attack-recovery routine at `0x481dd0`, which walks a descending word
// ladder at `0x4c2860` until the value reaches an entry and takes the signed
// byte at the matching step of `0x4c289c`. Both tables are 29 entries and
// the ladder terminates on zero. So 13 is the pivot at no bonus, 15 gives
// one, 17 two, 19 three, 21 four, 25 five, and a hundred eleven; below the
// pivot 11 costs one, 9 two, down to a floor of −6. `observed`
inline constexpr std::array<int, 29> kAttributeLadder{
    500, 400, 350, 300, 275, 250, 225, 200, 175, 150, 125, 100, 75, 50, 40,
    35,  30,  25,  21,  19,  17,  15,  13,  11,  9,   7,   5,   3,  0};
inline constexpr std::array<int, 29> kAttributeBonus{30, 25, 20, 19, 18, 17, 16, 15, 14, 13,
                                                     12, 11, 10, 9,  8,  7,  6,  5,  4,  3,
                                                     2,  1,  0,  -1, -2, -3, -4, -5, -6};

[[nodiscard]] inline int attribute_bonus(int value) noexcept {
    if (value >= kAttributeLadder[0]) {
        return kAttributeBonus[0];
    }
    std::size_t i = 0;
    while (kAttributeLadder[i] != 0) {
        ++i;
        if (value >= kAttributeLadder[i]) {
            break;
        }
    }
    return kAttributeBonus[i];
}

// **Where a new game begins**, out of `0x453ea0` — the routine that names the
// map and places the party in the same breath:
//
//     mov  eax, 0xa0
//     mov  dword [0x908ca0], eax         ; the party's z, +0x30
//     push str.oute3.odm                 ; "oute3.odm"
//     mov  dword [0x908c98], 0xffffda00  ; x, +0x28  = -9728
//     mov  dword [0x908c9c], 0xffffd3c9  ; y, +0x2c  = -11319
//     mov  dword [0x908ca4], 0x200       ; the facing, +0x34 = 512 of 2048
//     mov  dword [0x908ca8], 0           ; the pitch, +0x38
//
// So a new party stands in **New Sorpigal** at (-9728, -11319, 160) facing a
// quarter turn, and the map's name is the executable's own string beside the
// `-window` and `-nomovie` switches. `observed`
//
// The game's y is the horizontal axis this engine calls z, and the game's z is
// the height this engine calls y.
inline constexpr std::string_view kNewGameMap = "OutE3.Odm";
inline constexpr float kNewGameX = -9728.0f;
inline constexpr float kNewGameHeight = 160.0f;
inline constexpr float kNewGameZ = -11319.0f;
inline constexpr int kNewGameFacing = 512;  // of 2048 to the turn
inline constexpr int kFacingTurn = 2048;

// The four classes a party starts as. The names are `Class.txt` headings, and
// which four is this engine's choice: the table lists all eighteen with their
// promotions and says nothing about starting parties. `inferred`
inline constexpr std::array<std::string_view, 4> kStartingClasses{"Knight", "Paladin", "Archer",
                                                                  "Cleric"};

// The six a new character may be: `Class.txt`'s every third heading, the
// rows the promotion prose names as starting points. `observed` for the
// headings, `inferred` for reading the other twelve as promotions only.
inline constexpr std::array<std::string_view, 6> kBaseClasses{"Knight",  "Cleric", "Sorcerer",
                                                              "Paladin", "Archer", "Druid"};

// Which of those learn spells, and so start with spell points. `inferred`
[[nodiscard]] inline bool casts_spells(std::string_view class_name) noexcept {
    return class_name != "Knight";
}

// All eighteen, in the executable's own order — `GLOBAL.TXT` row 253 plus
// the id, which is also the order the two class tables below are indexed in.
// `observed`
inline constexpr std::array<std::string_view, 18> kClassNames{
    "Knight",   "Cavalier",    "Champion",     "Cleric",  "Priest",        "High Priest",
    "Sorcerer", "Wizard",      "Archmage",     "Paladin", "Crusader",      "Hero",
    "Archer",   "Battle Mage", "Warrior Mage", "Druid",   "Greater Druid", "Arch Druid"};

[[nodiscard]] inline int class_id(std::string_view name) noexcept {
    for (std::size_t i = 0; i < kClassNames.size(); ++i) {
        if (kClassNames[i] == name) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

// The six families the skill table is indexed by, from a class's name.
[[nodiscard]] inline int class_family_of(std::string_view name) noexcept {
    return class_family(class_id(name));
}

// **Age**, and what it costs. Three routines — the attack bonus, max hit
// points and recovery — each build a number from the world clock's year,
// the word at `+0x36`, the party word at `+0x141c` and a constant **1165**,
// then band it against `{50, 100, 150, 65535}` at `0x4c2834` and take a
// percentage from a four-byte row. `observed` at `0x47e2e8`, `0x481f3a` and
// `0x481d03`.
//
// That is the term this project recorded twice as an unexplained
// "day-of-week" contribution. It is not: a count of years plus 1165 — the
// year `stats.txt`'s own Age row is about — banded at fifty, a hundred and
// a hundred and fifty, with the percentage falling as it climbs. `inferred`
// that it is age, from the arithmetic and that row; `observed` for the
// bands and the curves.
inline constexpr std::array<int, 3> kAgeBands{50, 100, 150};
inline constexpr std::array<int, 4> kAgeHitPointPercent{100, 75, 40, 10};
// Spell points have a row of their own at `0x4c284c` and it is the odd one:
// **150** in the fifty-to-ninety-nine band, back to 100 at a hundred, then
// the same tenth past a hundred and fifty. The old grow wiser before they
// fail. `observed`
inline constexpr std::array<int, 4> kAgeSpellPointPercent{100, 150, 100, 10};
inline constexpr std::array<int, 4> kAgeAttackPercent{100, 100, 40, 10};
inline constexpr std::array<int, 4> kAgeRecoveryPercent{100, 100, 40, 10};

[[nodiscard]] inline constexpr int age_band(int years) noexcept {
    for (std::size_t i = 0; i < kAgeBands.size(); ++i) {
        if (years < kAgeBands[i]) {
            return static_cast<int>(i);
        }
    }
    return 3;
}

[[nodiscard]] inline constexpr int age_percent(const std::array<int, 4>& curve,
                                               int years) noexcept {
    return curve[static_cast<std::size_t>(age_band(years))];
}

// The worst condition a character is carrying, by the executable's own
// priority order, and the percentage it scales their numbers by. The
// recovery routine, the hit-point routine and the attack-bonus getter all
// make this walk and all three scale by what it finds. See
// src/game/conditions.hpp.
[[nodiscard]] inline int worst_condition_of(const Character& who) noexcept {
    return worst_condition([&who](int id) {
        switch (id) {
        case kConditionDead:
            return who.hit_points <= 0;
        case kConditionEradicated:
            return who.affliction == "Eradicated";
        case kConditionStoned:
            return who.affliction == "Stone" || who.affliction == "Stoned";
        case kConditionParalyzed:
            return who.affliction == "Paralyzed";
        case kConditionAsleep:
            return who.affliction == "Asleep";
        case kConditionDiseased:
            return who.diseased > 0;
        case kConditionPoisoned:
            return who.poisoned > 0;
        case kConditionInsane:
            return who.affliction == "Insane";
        case kConditionDrunk:
            return who.affliction == "Drunk";
        default:
            return false;
        }
    });
}

[[nodiscard]] inline int condition_scale(const Character& who) noexcept {
    return condition_percent(worst_condition_of(who));
}

// An attribute as a formula sees it: the character's own value, cut by
// whatever ails them and by the years they carry. The routines apply both
// percentages to the attribute term rather than to the result, and each
// routine has its own age curve. `observed`
[[nodiscard]] inline int ailing_attribute(const Character& who, Attribute which,
                                          const std::array<int, 4>& age_curve) noexcept {
    const int value = who.attribute(which) * condition_scale(who) / 100;
    return value * age_percent(age_curve, who.age) / 100;
}

// The same, for a caller that only cares what ails them.
[[nodiscard]] inline int ailing_attribute(const Character& who, Attribute which) noexcept {
    return who.attribute(which) * condition_scale(who) / 100;
}

// **What a class is worth**, traced. `0x481ea0` builds max hit points and
// `0x482090` max spell points, and both read the class id at `+0x12` of the
// character and index two tables with it: one **by class**, holding what a
// level is worth, and one **by class family** — the id divided by three —
// holding the base. `observed` at `0x4c2640`/`0x4c2630` for hit points and
// `0x4c2654`/`0x4c2638` for spell points.
//
// `Class.txt`'s prose is the check: "Cavaliers enjoy the benefit of an extra
// two hit points per level" against a Knight, and the table gives Knight 4
// and Cavalier 6.
inline constexpr std::array<int, 18> kClassHitPointsPerLevel{4, 6, 8, 2, 3, 4, 2, 3, 4,
                                                             3, 4, 5, 3, 4, 5, 2, 3, 4};
inline constexpr std::array<int, 6> kClassBaseHitPoints{30, 20, 20, 25, 25, 20};
inline constexpr std::array<int, 18> kClassSpellPointsPerLevel{0, 0, 0, 3, 4, 5, 3, 4, 5,
                                                               1, 2, 3, 1, 2, 3, 3, 4, 5};
inline constexpr std::array<int, 6> kClassBaseSpellPoints{0, 10, 10, 5, 5, 10};

// The routine's own shape: the base for the family, plus the class's own
// number for every level and every point of the attribute's bonus. Hit
// points take Endurance, spell points Personality — the getter asks for
// stat 3 and stat 2 beside the level at stat 14. `observed`; the further
// terms it folds in (a stat 7 for hit points, a stat 8 for spell points and
// a byte at `+0x1578`) are read but not named, and are left out.
[[nodiscard]] inline int class_hit_points(std::string_view name, int level, int endurance_bonus) {
    const int id = class_id(name);
    const int total =
        kClassBaseHitPoints[static_cast<std::size_t>(id / 3)] +
        (level + endurance_bonus) * kClassHitPointsPerLevel[static_cast<std::size_t>(id)];
    return total < 1 ? 1 : total;
}

// What a level costs in experience. The executable's own threshold was
// hunted and not found: the training hall's two lines ("Train to level %d
// for %d gold", "You need %d more experience to train to level %d") are
// fetched by an index the code computes rather than pushes, and no ladder of
// experience values sits in the data either. So this staircase — a thousand
// times the triangular number, which puts level two at 1000 and level ten at
// 45000 — is **this engine's own**. `inferred`
inline constexpr int kExperienceStep = 1000;

[[nodiscard]] inline constexpr int experience_for_level(int level) noexcept {
    return level < 2 ? 0 : kExperienceStep * (level - 1) * level / 2;
}

[[nodiscard]] inline constexpr int level_for_experience(int experience) noexcept {
    int level = 1;
    while (level < 200 && experience >= experience_for_level(level + 1)) {
        ++level;
    }
    return level;
}

[[nodiscard]] inline int class_spell_points(std::string_view name, int level,
                                            int personality_bonus) {
    const int id = class_id(name);
    if (kClassSpellPointsPerLevel[static_cast<std::size_t>(id)] == 0) {
        return 0;
    }
    const int total =
        kClassBaseSpellPoints[static_cast<std::size_t>(id / 3)] +
        (level + personality_bonus) * kClassSpellPointsPerLevel[static_cast<std::size_t>(id)];
    return total < 0 ? 0 : total;
}

// The four stored terms at `+0x1570`..`+0x1577`, in the order their getters
// take them.
enum class DerivedBonus : std::size_t {
    AttackBonus = 0,
    AttackDamage = 1,
    ShootBonus = 2,
    ShootDamage = 3,
};

inline constexpr std::array<int, 4> kDerivedBonusStatIds{15, 16, 19, 20};

// **What the armour class is made of**, out of the getter at `0x482860`: it
// asks both stat getters for **stat id 9**, adds the stored word at `+0x30`,
// adds the Speed row of the attribute ladder at `0x4c289c`, and **floors the
// total at zero** — `cmp edi, 1; setl al; dec eax; and eax, edi`, which is a
// branchless "negative becomes nothing". `observed`
[[nodiscard]] inline constexpr int traced_armor_class(int from_gear, int stored,
                                                      int speed_bonus) noexcept {
    const int total = from_gear + stored + speed_bonus;
    return total < 0 ? 0 : total;
}

// Derive what the class and the rolled attributes decide: hit points, spell
// points, armour and the starting spell. Rerolling a character at creation
// runs this again; every number is this engine's. `inferred`
inline void derive_start(Character& c) {
    c.max_hit_points =
        class_hit_points(c.class_name, 1, attribute_bonus(c.attribute(Attribute::Endurance)));
    // The two skills the class begins with, at one point each: the pair its
    // row in `0x4c2694` marks, not a guess off the class prose. `observed`
    c.skills.clear();
    for (const int slot : class_starting_skills(class_id(c.class_name))) {
        if (slot >= 0) {
            c.skills[std::string(kSkillNames[static_cast<std::size_t>(slot)])] = 1;
        }
    }
    c.hit_points = c.max_hit_points;
    c.known_spells.clear();
    c.max_spell_points = 0;
    if (casts_spells(c.class_name)) {
        c.max_spell_points = class_spell_points(
            c.class_name, 1, attribute_bonus(c.attribute(Attribute::Personality)));
        // Class init zeroes the known-spell arrays at 0x483e7f–0x483e8f; school
        // grants add each held magic school's first spell in start_campaign.
        // `observed` in MM6 1.2.
    }
    c.spell_points = c.max_spell_points;
    c.armor_bonus = 0;
    c.armor_class =
        traced_armor_class(0, c.armor_bonus, attribute_bonus(c.attribute(Attribute::Speed)));
    c.skill_points = 0;
}

// Take whatever experience has been earned and raise the character to the
// level it buys, recomputing what the class tables say that level is worth.
// The wounds a character carries are kept: only the maxima move, and the
// current values rise by as much as the maxima did. Returns how many levels
// were gained, for the message line.
// Set a character to a level and give it what the class tables say that
// level is worth, keeping whatever wounds are carried.
inline void level_up_to(Character& c, int level) {
    const int hp_before = c.max_hit_points;
    const int sp_before = c.max_spell_points;
    c.level = level;
    // Both routines scale their attribute term by the worst condition before
    // the ladder reads it.
    c.max_hit_points = class_hit_points(
        c.class_name, c.level,
        attribute_bonus(ailing_attribute(c, Attribute::Endurance, kAgeHitPointPercent)));
    c.max_spell_points =
        casts_spells(c.class_name)
            ? class_spell_points(c.class_name, c.level,
                                 attribute_bonus(ailing_attribute(c, Attribute::Personality,
                                                                  kAgeSpellPointPercent)))
            : 0;
    c.max_hit_points += c.max_hit_point_bonus;
    if (c.max_spell_points > 0) {
        c.max_spell_points += c.max_spell_point_bonus;
    }
    // The hit-point getter floors its answer at one; the engine keeps that.
    c.max_hit_points = c.max_hit_points < 1 ? 1 : c.max_hit_points;
    c.hit_points += c.max_hit_points - hp_before;
    c.spell_points += c.max_spell_points - sp_before;
}

// What the property setter's two "restore to the maximum" cases do: fill the
// pool and drop the stored term that had been stacked on its ceiling.
inline void restore_hit_points(Character& c) {
    c.max_hit_points -= c.max_hit_point_bonus;
    c.max_hit_point_bonus = 0;
    c.max_hit_points = c.max_hit_points < 1 ? 1 : c.max_hit_points;
    c.hit_points = c.max_hit_points;
}

inline void restore_spell_points(Character& c) {
    c.max_spell_points -= c.max_spell_point_bonus;
    c.max_spell_point_bonus = 0;
    c.max_spell_points = c.max_spell_points < 0 ? 0 : c.max_spell_points;
    c.spell_points = c.max_spell_points;
}

// What experience alone would buy, for the training hall to offer. The
// executable raises no level on its own, so this only reports.
inline int level_up(Character& c) {
    const int earned = level_for_experience(c.experience);
    if (earned <= c.level) {
        return 0;
    }
    const int gained = earned - c.level;
    const int hp_before = c.max_hit_points;
    const int sp_before = c.max_spell_points;
    c.level = earned;
    c.max_hit_points =
        class_hit_points(c.class_name, c.level, attribute_bonus(c.attribute(Attribute::Endurance)));
    c.max_spell_points =
        casts_spells(c.class_name)
            ? class_spell_points(c.class_name, c.level,
                                 attribute_bonus(c.attribute(Attribute::Personality)))
            : 0;
    c.hit_points += c.max_hit_points - hp_before;
    c.spell_points += c.max_spell_points - sp_before;
    // "%s is now Level %lu and has earned %lu Skill Points!" — the game's own
    // line says a level pays skill points; how many is this engine's.
    // `inferred`
    c.skill_points += gained * 2;
    return gained;
}

// Roll the seven attributes: 11 to 20, which is the range the original's own
// descriptions treat as ordinary for a starting character. `inferred`
inline void roll_attributes(Character& c, Mm6Random& random) {
    for (std::size_t a = 0; a < kAttributeCount; ++a) {
        c.attributes[a] = 11 + static_cast<int>(random.next() % 10);
    }
}

// Build a starting party.
//
// The names come from `npcnames.txt`, the game's own list, picked by the seed
// so a party is reproducible. Everything numeric is this engine's.
[[nodiscard]] inline std::array<Character, 4>
make_party(const data::NameTable& names, std::uint32_t seed,
           const std::array<std::string_view, 4>& classes = kStartingClasses) {
    std::array<Character, 4> party;
    Mm6Random random{seed};

    for (std::size_t i = 0; i < party.size(); ++i) {
        Character& c = party[i];
        c.class_name = std::string(classes[i]);
        c.face = static_cast<int>(random.next() % kFaceCount);
        c.name = std::string(names.name(face_is_female(c.face), random.next()));
        roll_attributes(c, random);
        derive_start(c);
    }
    return party;
}

// The field names a character sheet shows, which are `stats.txt`'s own rows in
// its own order: the seven attributes, then hit points, armour class and the
// rest. Returns the table's row text so nothing is spelled twice.
[[nodiscard]] inline std::string_view stat_label(const data::DescriptionTable& stats,
                                                 std::size_t row) {
    const auto& entries = stats.entries();
    return row < entries.size() ? std::string_view(entries[row].name) : std::string_view{};
}

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_PARTY_HPP
