#include "game/game_session.hpp"

#include <limits>
#include <utility>

#include "game/enchant.hpp"
#include "game/spirit_mind_light.hpp"
#include "game/traps.hpp"

namespace starhaven::game {
void GameSession::arrive_at(const world::MapTravel& travel) {
    camera.position = world::to_render_space(travel.x, travel.y, travel.z);
    camera.position.y += kEyeHeight;
    camera.yaw = yaw_from_facing(travel.facing);
    camera.pitch = 0.0f;
}

bool GameSession::apply_doors(const WalkOutcome& outcome) {
    bool doors_moved = false;
    for (const auto& [id, state] : outcome.doors) {
        for (auto& door : session.doors) {
            if (!std::cmp_equal(door.id, id)) {
                continue;
            }
            // Only the destination changes here; the frame loop
            // slides the geometry there at the door's own speed.
            door.open = state == 2 ? !door.open : state != 0;
            doors_moved = true;
            break;
        }
    }
    return doors_moved;
}

bool GameSession::recover_from_defeat() {
    bool anyone = false;
    for (const auto& member : party) {
        anyone = anyone || member.hit_points > 0;
    }
    if (anyone)
        return false;
    clock.advance_hours(7 * kHoursPerDay);
    reputation -= 10;
    for (auto& member : party) {
        member.hit_points = 1;
        member.poisoned = 0;
        member.diseased = 0;
        member.affliction.clear();
    }
    return true;
}

void GameSession::arrive_at_refuge() {
    arrive_at_start();
    camera.yaw = 0.6f;
    camera.pitch = -0.3f;
    party_recovery = 0;
    pending_round = false;
}

RestResult GameSession::camp() {
    const bool disturbed = battle.anything_near(session, camera.position, kRestDisturbance);
    // The camp's appetite, less the best food-saver hired, never
    // below the one day the professions' own floors state.
    int saved = 0;
    for (const auto& h : hirelings) {
        saved = std::max(saved, h.benefit.food_saved_camping);
    }
    const int cost = std::max(1, kRestFoodCost - saved);
    return sleep_party(disturbed, cost);
}

std::string GameSession::tavern_service(const data::BuildingStatsEntry& shop, int choice,
                                        const data::NpcNewsTable& news) {
    const auto offers = tavern_offers(shop);
    if (shop.type != "Tavern" || choice < 0 || std::cmp_greater_equal(choice, offers.size()))
        return {};
    const int price = offers[static_cast<std::size_t>(choice)].price;
    if (gold < price)
        return "You do not have enough gold.";
    std::string reply;
    switch (choice) {
    case 0:
        if (sleep_party(false, 0) != RestResult::Rested)
            return "Nobody can rent a room.";
        reply = "The party rests for eight hours.";
        break;
    case 1:
        if (party_food >= std::numeric_limits<int>::max())
            return "Your packs are full.";
        ++party_food;
        reply = "One day's food added.";
        break;
    case 2: {
        const auto drinker = std::ranges::find_if(party, [](const auto& member) {
            return member.can_act() && member.affliction.empty();
        });
        if (drinker == party.end())
            return "Nobody wants a drink.";
        drinker->affliction = "Drunk";
        drinker->affliction_minute = clock.minutes();
        reply = drinker->name + " has a drink.";
        break;
    }
    default:
        if (news.entries().empty())
            return "There is no news today.";
        reply =
            data::cp1252_to_utf8(news.entries()[misc_random.next() % news.entries().size()].text);
        if (reply.empty())
            return "There is no news today.";
        break;
    }
    gold -= price;
    return reply;
}

RestResult GameSession::sleep_party(bool disturbed, int cost) {
    const RestResult result = rest(party, clock, disturbed, party_food, cost);
    if (result == RestResult::Rested) {
        // A rest ends every spell: the original's own rest routine
        // walks the party's sixteen slots and each character's
        // sixteen and expires them all. See src/game/buffs.hpp.
        party_buffs.clear();
        for (auto& who : party) {
            who.buffs.clear();
        }
        // And the wearing-down starts again from nothing.
        hours_awake = 0;
        fatigue_hour = clock.minutes() / kMinutesPerHour;
        // What lasts until a rest ends with one, fountains included.
        for (auto& member : party) {
            member.rest_expires();
        }
        for (int a = 25; a <= 31; ++a) {
            script_state.variables[a] = 0;
        }
    }
    return result;
}

TrapResult GameSession::resolve_trap(int chest) {
    TrapResult result;
    if (chest < 0 || opened_chests.contains(chest))
        return result;
    auto& took = result.message;
    const auto chest_index = static_cast<std::size_t>(chest);
    const bool trapped =
        chest_index < session.chest_flags.size() && (session.chest_flags[chest_index] & 1U) != 0;
    if (trapped) {
        // The hirelings' promised points, one per trade held.
        std::set<int> hireling_trades;
        for (const auto& h : hirelings) {
            if (h.benefit.disarm_bonus > 0) {
                hireling_trades.insert(h.benefit.disarm_bonus);
            }
        }
        int hireling_points = 0;
        for (const int points : hireling_trades) {
            hireling_points += points;
        }
        // The original spends the acting character's skill; this
        // shell has no chosen portrait yet, so the best hand in
        // the party stands in. `inferred`
        int disarm = 0;
        for (const auto& member : party) {
            disarm = std::max(disarm, character_disarm_value(member, hireling_points));
        }
        if (disarm_check(disarm, session.lock_difficulty, misc_random)) {
            took = "A trap clicks, disarmed.  ";
        } else {
            const TrapElement element = trap_element(misc_random);
            // One roll shared by the whole party, the Trap
            // column's worth of d20s; each member may leap
            // clear by Perception, and resistance answers the
            // element for the rest.
            const int rolled = trap_damage(session.trap_difficulty, misc_random);
            for (std::size_t i = 0; i < party.size(); ++i) {
                auto& member = party[i];
                int perception = 0;
                if (const auto it = member.skills.find("Perception"); it != member.skills.end()) {
                    perception = it->second;
                }
                // The record already holds the packed byte the
                // dodge wants; nothing needs repacking.
                // "Point bonus to Perception skill" — a Scout's or
                // a Psychic's, on top of the character's own byte.
                perception += best_hired(hirelings, &HireBenefit::perception_bonus);
                if (perception_dodges(perception, misc_random)) {
                    result.dodged[i] = true;
                    continue;
                }
                const int through =
                    after_resistance(rolled, resistance_to(member, trap_element_type(element)));
                member.hit_points = std::max(0, member.hit_points - through);
            }
            took = "A ";
            took += trap_element_name(element);
            took += " trap explodes!  ";
        }
    }
    return result;
}
StrikeResult GameSession::strike(const data::MonsterStatsTable& monster_stats,
                                 const data::ItemStatsTable& item_stats,
                                 const data::RandomItemTable& random_items,
                                 const data::StandardBonusTable& standard_bonuses,
                                 const data::SpecialBonusTable& special_bonuses,
                                 const data::DescriptionTable& skill_table,
                                 std::optional<render::Vec3> aim) {
    // The weapon skill behind a swing: the striker's points in the equipped
    // weapon's own Skill Group plus the best hired master's, split into what
    // that skill's SKILLDES.TXT lines actually grant.
    const auto weapon_skill_of = [&](const Character& who) -> SkillPower {
        const int held = who.equipped[static_cast<std::size_t>(Slot::Weapon)];
        const auto* row = held > 0 ? item_stats.at(static_cast<std::size_t>(held)) : nullptr;
        if (row == nullptr || row->skill_group.empty()) {
            return {};
        }
        int points = 0;
        if (const auto it = who.skills.find(row->skill_group); it != who.skills.end()) {
            points = skill_points(it->second);
        }
        int mastered = 0;
        for (const auto& h : hirelings) {
            mastered = std::max(mastered, h.benefit.weapon_skill_bonus);
        }
        points += mastered;
        const auto* skill = skill_table.find(row->skill_group);
        if (points <= 0 || skill == nullptr) {
            return {};
        }
        return skill_power(skill->text, points);
    };
    // A blow lands on whatever the party is aiming at, in reach, alive.
    // A drawn bow — the Missile equip type, the item table's own word —
    // reaches to missile range; everyone else needs arm's length.
    const auto reach_of = [&](const Character& who) {
        const int held = who.equipped[static_cast<std::size_t>(Slot::Weapon)];
        const auto* row = held > 0 ? item_stats.at(static_cast<std::size_t>(held)) : nullptr;
        return row != nullptr && row->equip_type == data::ItemEquipType::Missile ? kMissileRange
                                                                                 : kPartyReach;
    };
    const render::Vec3 forward = aim.value_or(camera.forward());
    float longest = kPartyReach;
    for (const auto& member : party) {
        if (member.can_act() && !member.afraid()) {
            longest = std::max(longest, reach_of(member));
        }
    }
    if (const std::size_t target = aimed_actor(session, battle, camera.position, forward, longest);
        target != kNoActor) {
        const auto& actor = session.actors[target];
        const float away = std::sqrt(
            body_range_squared(camera.position, actor.position, actor_body(session, actor).height));
        for (int tries = 0; tries < 4; ++tries) {
            const auto who = static_cast<std::size_t>(striker);
            striker = (striker + 1) % static_cast<int>(party.size());
            // The unconscious and the held-under act for nobody, and
            // the afraid keep their feet but lose their swing.
            if (!party[who].can_act() || party[who].afraid() || reach_of(party[who]) < away) {
                continue;
            }
            // The held weapon's special rider, if its prose rolls.
            EnchantPower rider;
            if (const int sp = party[who].worn_special[static_cast<std::size_t>(Slot::Weapon)];
                sp > 0) {
                if (const auto* bonus = special_bonuses.at(static_cast<std::size_t>(sp))) {
                    rider = special_power(*bonus);
                }
            }
            // Bless and Heroism, out of the character's own slots:
            // "a bonus to hit increased by 5 + 1 per point of skill"
            // and "increases the damage ... by 5 + 1 point per
            // point", which is what their rows say and what the
            // slots now carry.
            SkillPower swung = weapon_skill_of(party[who]);
            if (const int blessed = party[who].buffs.power(CharacterBuff::Bless, clock.minutes());
                blessed > 0) {
                swung.to_hit += kBlessBase + blessed;
            }
            if (const int heroic = party[who].buffs.power(CharacterBuff::Heroism, clock.minutes());
                heroic > 0) {
                swung.damage += kBlessBase + heroic;
            }
            std::string blow = battle.strike(
                target, party[who], packs[who], session, monster_stats, item_stats, random_items,
                standard_bonuses, special_bonuses, swung, rider.extra_damage, rider.damage_element,
                best_hired(hirelings, &HireBenefit::weapon_skill_bonus));
            if (!blow.empty()) {
                pending_round = turn_based;
                // The original's own recovery, in `Rec` points: the
                // table at 0x4c2750 answers for whatever is in hand
                // — 100 for a bare fist — and worn armour and a
                // held shield add their own entries on top, halved
                // by their skill's expert line and gone at master.
                // See src/game/skills.hpp.
                const auto gear_of = [&](Slot slot) -> const data::ItemStatsEntry* {
                    const auto i = static_cast<std::size_t>(slot);
                    const int id = party[who].equipped[i];
                    if (id <= 0 || party[who].equipped_broken[i]) {
                        return nullptr;
                    }
                    return item_stats.at(static_cast<std::size_t>(id));
                };
                const auto lift_for = [&](const data::ItemStatsEntry& row) {
                    int points = 0;
                    if (const auto it = party[who].skills.find(row.skill_group);
                        it != party[who].skills.end()) {
                        points = skill_points(it->second);
                    }
                    const auto* skill = skill_table.find(row.skill_group);
                    return skill != nullptr && points > 0
                               ? skill_power(skill->text, points).armor_penalty_lift
                               : 0;
                };
                int rec_points = kBareHandRecovery;
                if (const auto* held_row = gear_of(Slot::Weapon);
                    held_row != nullptr && !held_row->skill_group.empty()) {
                    // A group the table does not name — "Club", which
                    // ITEMS.TXT gives three weapons — leaves the
                    // bare-hand default standing, as the routine does.
                    if (const int cost = gear_recovery(held_row->skill_group); cost > 0) {
                        rec_points = cost;
                    }
                }
                // A Squire's "armor and weapon skills are increased"
                // reaches the drag too: enough hired points lift the
                // penalty the way a rung does.
                const int hired_armour = best_hired(hirelings, &HireBenefit::armor_skill_bonus);
                for (const Slot slot : {Slot::Armor, Slot::Shield}) {
                    const auto* row = gear_of(slot);
                    if (row == nullptr || row->skill_group.empty()) {
                        continue;
                    }
                    const int lift = std::min(2, lift_for(*row) + (hired_armour > 0 ? 1 : 0));
                    rec_points += worn_recovery_penalty(gear_recovery(row->skill_group), lift);
                }
                // The original drains recovery half again as fast for
                // a character wearing an unbroken item "of Recovery",
                // the special table's row 17 — traced at 0x488605.
                // Haste keeps the same figure as this engine's own
                // reading of the spell.
                float haste = 1.0f;
                for (std::size_t slot = 0; slot < kSlotCount; ++slot) {
                    if (party[who].equipped[slot] > 0 && !party[who].equipped_broken[slot] &&
                        party[who].worn_special[slot] == kSpecialOfRecovery) {
                        haste = kOfRecoveryDrain;
                        break;
                    }
                }
                if (clock.minutes() < party[who].haste_until) {
                    haste = kOfRecoveryDrain;
                }
                // What the routine then takes back off the total:
                // the Speed bonus off the sheet's own ladder, the
                // level of a Sword, Axe or Bow held at expert or
                // better, and a flat 20 for anything worn "of
                // Swiftness". The result floors at nothing.
                // The routine scales the Speed term by the worst
                // condition before the ladder reads it, so a poisoned
                // character recovers as though slower.
                rec_points -= attribute_bonus(
                    ailing_attribute(party[who], Attribute::Speed, kAgeRecoveryPercent));
                if (const auto* held_row = gear_of(Slot::Weapon);
                    held_row != nullptr && skill_quickens_attack(held_row->skill_group)) {
                    if (const auto it = party[who].skills.find(held_row->skill_group);
                        it != party[who].skills.end() && rank_of(it->second) >= 1) {
                        rec_points -= skill_points(it->second);
                    }
                }
                for (std::size_t slot = 0; slot < kSlotCount; ++slot) {
                    const int id = party[who].equipped[slot];
                    if (id <= 0 || party[who].equipped_broken[slot]) {
                        continue;
                    }
                    const bool swift =
                        party[who].worn_special[slot] == kSpecialOfSwiftness ||
                        std::ranges::find(kSwiftArtifacts, id) != kSwiftArtifacts.end();
                    if (swift) {
                        rec_points -= kSwiftItemRelief;
                        break;
                    }
                }
                rec_points = std::max(0, rec_points);
                party_recovery = recovery_seconds(rec_points) / haste;
                return {who, std::move(blow)};
            }
            break;
        }
        return {};
    }
    return {std::nullopt, "No target in reach"};
}
}  // namespace starhaven::game
