#ifndef STARHAVEN_GAME_MONSTER_AI_HPP
#define STARHAVEN_GAME_MONSTER_AI_HPP

// Monsters that move, and that are drawn from the side you see them from.
//
// The frame table gives five views of a directional sprite and the monster
// table gives how far and how fast each kind moves; see docs/formats/dsft.md
// and docs/formats/text-tables.md.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string_view>
#include <vector>

#include "core/data/monster_stats.hpp"
#include "core/random.hpp"
#include "core/render/math3d.hpp"
#include "core/world/map_session.hpp"
#include "game/spatial.hpp"

namespace starhaven::game {

// How one kind of monster moves, from its `MONSTERS.TXT` row.
struct MonsterMotion {
    float speed = 0.0f;   // world units per second
    float roam = 0.0f;    // how far from where it started it will wander
    float notice = 0.0f;  // how near the party has to be for it to react
    bool flees = false;   // a Wimp runs the other way
    bool ranged = false;
    bool flying = false;  // the Fly column: it keeps its height, not the floor's
    // The body, from the DMONLIST record where it states one: a dragon
    // takes up a dragon's worth of floor and a bat a bat's.
    ActorBody body;

    [[nodiscard]] bool still() const noexcept { return speed <= 0.0f; }
};

// How far each of the table's four movement words lets a monster wander. The
// table gives the word, not a distance, so these are this engine's reading of
// it: one, two, four and eight terrain tiles. `inferred`
inline constexpr float kRoamShort = 512.0f;
inline constexpr float kRoamMedium = 1024.0f;
inline constexpr float kRoamLong = 2048.0f;
inline constexpr float kRoamFree = 4096.0f;

// And how near the party gets before each kind of AI reacts. Also a reading of
// words rather than a number the table gives. `inferred`
inline constexpr float kNoticeAggressive = 3000.0f;
inline constexpr float kNoticeNormal = 1500.0f;
inline constexpr float kNoticeWimp = 1000.0f;

// The table's speed column is a bare number — 120 to 300 across the 173
// monsters — with no unit. Treating it as world units per second puts the
// fastest at half the party's pace, which is the relation the original has.
// `inferred`
inline constexpr float kSpeedScale = 1.0f;

[[nodiscard]] inline MonsterMotion motion_for(const data::MonsterStatsEntry& monster) {
    MonsterMotion out;
    out.speed = static_cast<float>(monster.speed) * kSpeedScale;
    out.flying = monster.flying;
    out.ranged = monster.attacks[0].flies || monster.attacks[1].flies;

    if (monster.movement == "Short") {
        out.roam = kRoamShort;
    } else if (monster.movement == "Med") {
        out.roam = kRoamMedium;
    } else if (monster.movement == "Long") {
        out.roam = kRoamLong;
    } else if (monster.movement == "Free") {
        out.roam = kRoamFree;
    }

    // Nine of the 173 have a hostility of 0 and every other one has 4. Those
    // nine keep to themselves.
    if (monster.hostility > 0) {
        if (monster.ai_type == "Aggress" || monster.ai_type == "Suicidal") {
            out.notice = kNoticeAggressive;
        } else if (monster.ai_type == "Normal") {
            out.notice = kNoticeNormal;
        } else if (monster.ai_type == "Wimp") {
            out.notice = kNoticeWimp;
            out.flees = true;
        }
    }
    return out;
}

// Which of a directional sprite's five views to draw, and whether to mirror
// it.
struct SpriteView {
    int index = 0;
    bool mirror = false;
};

// `facing` is the direction the thing faces and `to_viewer` the direction from
// it to the eye, both as angles in the renderer's ground plane.
//
// The five views are angles relative to the viewer, not compass headings: view
// 0 is the front, view 4 the back, view 2 the profile, and the other half of
// the circle is the same five mirrored. Measured, not assumed — see
// docs/formats/dsft.md. The native profile faces screen right.
[[nodiscard]] inline SpriteView sprite_view(float facing, float to_viewer) noexcept {
    constexpr float kPi = 3.14159265f;
    float relative = to_viewer - facing;
    while (relative > kPi) {
        relative -= 2.0f * kPi;
    }
    while (relative < -kPi) {
        relative += 2.0f * kPi;
    }
    const float step = kPi / 4.0f;  // five views spanning half a turn
    int index = static_cast<int>(std::lround(std::fabs(relative) / step));
    index = index < 0 ? 0 : (index > 4 ? 4 : index);
    // The camera reflects X to put east on the right when looking north.
    // The front and rear have no second view to flip between.
    return {index, index != 0 && index != 4 && relative > 0.0f};
}

// How long a monster keeps one heading before choosing another, in seconds.
inline constexpr float kWanderInterval = 3.0f;

// How far apart two monsters keep. Less than twice the radius, because a crowd
// that cannot overlap at all jams in a corridor. `inferred`
inline constexpr float kMonsterSpacing = 72.0f;

// How far from the party a monster still tests itself against the level's
// walls. Sweeping four hundred monsters against three thousand polygons costs
// five milliseconds a frame; sweeping the dozen you could see costs nothing,
// and one that has drifted into a wall while you were elsewhere is pushed out
// on the step after you come near. `inferred`
inline constexpr float kWallTestRange = 6000.0f;

// The moving monsters of one loaded map.
//
// The map's event file has room for a facing and a velocity per actor, and
// ships them zeroed on every actor of every map, so movement is entirely this
// engine's: nothing is being contradicted, and nothing is being reproduced
// either. See docs/formats/event-actors.md.
class Mob {
public:
    // Take the session's actors as they stand: where each one is now is where
    // it belongs, and what it is decides how it moves.
    void reset(const world::MapSession& session, const data::MonsterStatsTable& monsters,
               std::uint32_t seed) {
        states_.clear();
        random_ = Mm6Random{seed};
        states_.reserve(session.actors.size());
        recruit(session, monsters);
    }

    // Take in actors appended after the reset — what a summon adds.
    void recruit(const world::MapSession& session, const data::MonsterStatsTable& monsters) {
        for (std::size_t i = states_.size(); i < session.actors.size(); ++i) {
            const auto& actor = session.actors[i];
            State s;
            s.home = actor.position;
            s.facing = angle_of(random_.next());
            s.timer = static_cast<float>(random_.next() % 1000) / 1000.0f * kWanderInterval;
            const auto id = static_cast<std::size_t>(actor.monster_id);
            if (actor.monster_id > 0 && id <= monsters.entries().size()) {
                s.motion = motion_for(monsters.entries()[id - 1]);
            }
            s.motion.body = actor_body(session, actor);
            states_.push_back(s);
        }
    }

    // Move everything one step. The session's actor positions are what change.
    //
    // `is_alive` says which actors still move; a caller with no fight going on
    // can pass one that always says yes.
    template <typename AliveFn>
    void update(float dt, world::MapSession& session, const render::Vec3& party, AliveFn is_alive) {
        if (states_.size() != session.actors.size() || dt <= 0.0f) {
            return;
        }
        for (std::size_t i = 0; i < states_.size(); ++i) {
            if (!is_alive(i)) {
                continue;
            }
            step(dt, states_[i], session.actors[i], session, party);
        }
        separate(session, party, is_alive);
    }

    void update(float dt, world::MapSession& session, const render::Vec3& party) {
        update(dt, session, party, [](std::size_t) { return true; });
    }

    [[nodiscard]] float facing(std::size_t actor) const noexcept {
        return actor < states_.size() ? states_[actor].facing : 0.0f;
    }
    [[nodiscard]] std::size_t size() const noexcept { return states_.size(); }

private:
    struct State {
        render::Vec3 home;
        float facing = 0.0f;
        float timer = 0.0f;
        bool moving = true;
        float sight_timer = 0.0f;
        bool sees_party = false;
        MonsterMotion motion;
    };

    static float angle_of(std::uint16_t r) noexcept {
        constexpr float kTwoPi = 6.2831853f;
        return static_cast<float>(r % 4096) / 4096.0f * kTwoPi;
    }

    // Nobody stands inside anybody. Monsters are bucketed by terrain tile so
    // that a map with four hundred of them does not cost four hundred squared
    // comparisons a frame.
    template <typename AliveFn>
    void separate(world::MapSession& session, const render::Vec3& party, AliveFn is_alive) {
        buckets_.clear();
        for (std::size_t i = 0; i < states_.size(); ++i) {
            if (!is_alive(i)) {
                continue;
            }
            auto& actor = session.actors[i];
            const auto body = states_[i].motion.body;
            const float feet = party.y - kEyeHeight;
            if (actor.position.y <= feet + kBodyHeight && actor.position.y + body.height >= feet)
                actor.position = push_out_of(actor.position, party,
                                             body.radius + kPartySpacing - kMonsterRadius);
            buckets_[key_of(actor.position)].push_back(i);
        }

        for (const auto& [key, here] : buckets_) {
            for (const std::size_t i : here) {
                for (int dz = -1; dz <= 1; ++dz) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const auto neighbour =
                            buckets_.find(key + static_cast<std::int64_t>(dz) * kBucketStride +
                                          static_cast<std::int64_t>(dx));
                        if (neighbour == buckets_.end()) {
                            continue;
                        }
                        for (const std::size_t j : neighbour->second) {
                            if (j <= i) {
                                continue;
                            }
                            auto& at = session.actors[i].position;
                            const auto other = session.actors[j].position;
                            if (at.y < other.y + states_[j].motion.body.height &&
                                other.y < at.y + states_[i].motion.body.height)
                                at = push_out_of(at, other, kMonsterSpacing);
                        }
                    }
                }
            }
        }
    }

    // One bucket per terrain tile, flattened into a single integer.
    static constexpr std::int64_t kBucketStride = 1 << 20;
    static std::int64_t key_of(const render::Vec3& at) noexcept {
        const auto x = static_cast<std::int64_t>(std::floor(at.x / 512.0f));
        const auto z = static_cast<std::int64_t>(std::floor(at.z / 512.0f));
        return z * kBucketStride + x;
    }

    static float distance_xz(const render::Vec3& a, const render::Vec3& b) noexcept {
        const float dx = a.x - b.x;
        const float dz = a.z - b.z;
        return std::sqrt(dx * dx + dz * dz);
    }

    void step(float dt, State& state, world::SessionActor& actor, const world::MapSession& session,
              const render::Vec3& party) {
        if (state.motion.still()) {
            return;
        }
        const float to_party = distance_xz(actor.position, party);

        const auto body = state.motion.body;
        float distance = state.motion.speed * dt;
        state.sight_timer -= dt;
        if (to_party >= state.motion.notice) {
            state.sees_party = false;
            state.sight_timer = 0.0f;
        } else if (state.sight_timer <= 0.0f) {
            state.sees_party = clear_sight(session, party, actor.position, body.height);
            state.sight_timer = 0.25f;
        }
        if (state.sees_party) {
            const float bearing =
                std::atan2(party.z - actor.position.z, party.x - actor.position.x);
            constexpr float kPi = 3.14159265f;
            state.facing = state.motion.flees ? bearing + kPi : bearing;
            // Spend only the part of a turn needed to reach fighting distance.
            // Shooters keep a lane open and cowards stop once safely away.
            const float gap = state.motion.flees
                                  ? 750.0f - to_party
                                  : to_party - (state.motion.ranged ? kCloseRange : kStandOff);
            distance = std::min(distance, gap);
            state.moving = distance > 0;
        } else {
            state.timer -= dt;
            if (state.timer <= 0.0f) {
                state.timer = kWanderInterval;
                state.moving = random_.next() % 4 != 0;  // three steps in four
                state.facing = angle_of(random_.next());
            }
            // Wandering has a leash: past it, the next heading is homeward.
            if (distance_xz(actor.position, state.home) > state.motion.roam) {
                state.facing =
                    std::atan2(state.home.z - actor.position.z, state.home.x - actor.position.x);
                state.moving = true;
            }
        }

        if (!state.moving) {
            return;
        }
        const render::Vec3 direction{std::cos(state.facing), 0, std::sin(state.facing)};
        // A whole turn can cover several body diameters. Resolve each piece
        // independently so that a trunk cannot be skipped between endpoints.
        const int pieces =
            std::max(1, static_cast<int>(std::ceil(distance / std::min(32.0f, body.radius))));
        const float stride = distance / static_cast<float>(pieces);
        for (int i = 0; i < pieces; ++i) {
            const auto from = actor.position;
            auto to = from + direction * stride;
            if (to_party < kWallTestRange) {
                to = slide_scenery(session, from, to, body.radius, body.height);
                // At a head-on contact the slide has no tangent. Pick one
                // consistently until the direct approach opens up again.
                if (state.sees_party && flat_squared(from, to) < 0.25f * stride * stride) {
                    const auto side = render::Vec3{-direction.z, 0, direction.x};
                    to = slide_scenery(session, from, from + side * stride, body.radius,
                                       body.height);
                }
                to = session.collision.slide(from, to, body.radius, body.height);
            } else {
                session.decorations_near(to.x, to.z, nearby_);
                for (const auto id : nearby_)
                    to = slide_decoration(session, session.decorations[id], from, to, body.radius,
                                          body.height);
            }
            if (session.outdoor()) {
                const float ground = session.terrain_height_at(to.x, to.z);
                if (!state.motion.flying && ground > from.y + kStepHeight)
                    break;
                to.y = state.motion.flying ? std::max(from.y, ground + body.height) : ground;
            }
            actor.position = to;
        }
    }

    // How near a monster comes before it stops walking into you.
    static constexpr float kStandOff = 200.0f;

    std::vector<State> states_;
    std::vector<std::size_t> nearby_;  // reused so a step allocates nothing
    std::map<std::int64_t, std::vector<std::size_t>> buckets_;
    Mm6Random random_{1};
};

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_MONSTER_AI_HPP
