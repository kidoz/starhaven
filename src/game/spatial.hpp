#ifndef STARHAVEN_GAME_SPATIAL_HPP
#define STARHAVEN_GAME_SPATIAL_HPP

#include <algorithm>
#include <cmath>

#include "core/world/map_session.hpp"

namespace starhaven::game {

// Player proportions, in MM6 world units. A terrain cell is 512 across, so a
// body a little under a third of a cell wide walks through doorways.
inline constexpr float kBodyRadius = 64.0f;
// Leave clearance in 256-unit rooms such as the Alamos crystal chamber.
// An eye above that ceiling cannot see or use the decoration below it.
inline constexpr float kBodyHeight = 192.0f;
inline constexpr float kEyeHeight = 160.0f;
inline constexpr float kStepHeight = 96.0f;  // stairs this tall are walked up

inline constexpr float kMonsterRadius = 48.0f;
inline constexpr float kMonsterHeight = 160.0f;
inline constexpr float kPartySpacing = 96.0f;
// Second distance threshold at 0x402317. Its use for shooter spacing is inferred.
inline constexpr float kCloseRange = 1024.0f;

struct ActorBody {
    float radius = kMonsterRadius;
    float height = kMonsterHeight;
};

[[nodiscard]] inline ActorBody actor_body(const world::MapSession& session,
                                          const world::SessionActor& actor) {
    ActorBody body;
    if (actor.monster_id > 0) {
        if (const auto* row = session.monsters.at(static_cast<std::size_t>(actor.monster_id - 1))) {
            if (row->radius > 0)
                body.radius = static_cast<float>(row->radius);
            if (row->height > 0)
                body.height = static_cast<float>(row->height);
        }
    }
    return body;
}

// Use the same torso sight line in both directions. Rebuilt door geometry
// participates in the next query, just like walls and outdoor ridges.
[[nodiscard]] inline bool clear_sight(const world::MapSession& session, render::Vec3 eye,
                                      render::Vec3 base, float height) {
    base.y += height * 0.5f;
    return !session.collision.sweep_sphere(
        eye, base, 0.0f, session.outdoor() ? &session.terrain : nullptr, &session.water_tile);
}

[[nodiscard]] inline float flat_squared(render::Vec3 a, render::Vec3 b) noexcept {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return dx * dx + dz * dz;
}

// Measure reach to the body's vertical span. Both sides can answer a
// melee blow at the same distance, including on stairs.
[[nodiscard]] inline float body_range_squared(render::Vec3 eye, render::Vec3 base,
                                              float height) noexcept {
    const float dy = eye.y - std::clamp(eye.y, base.y, base.y + height);
    return flat_squared(eye, base) + dy * dy;
}

// Move `at` out of a circle of `radius` around `centre`, if it is inside.
[[nodiscard]] inline render::Vec3 push_out_of(render::Vec3 at, const render::Vec3& centre,
                                              float radius) noexcept {
    const float dx = at.x - centre.x;
    const float dz = at.z - centre.z;
    const float squared = dx * dx + dz * dz;
    if (squared >= radius * radius) {
        return at;
    }
    // Dead centre has no direction to leave by; any one will do.
    const float length = std::sqrt(squared);
    const float nx = length > 0.001f ? dx / length : 1.0f;
    const float nz = length > 0.001f ? dz / length : 0.0f;
    at.x = centre.x + nx * radius;
    at.z = centre.z + nz * radius;
    return at;
}

// A spawn or old save can already overlap a trunk. Allow escape without
// snapping the camera sideways or driving the body deeper into the trunk.
[[nodiscard]] inline render::Vec3 slide_decoration(const world::MapSession& session,
                                                   const world::SessionDecoration& d,
                                                   render::Vec3 from, render::Vec3 to, float radius,
                                                   float height) {
    const float clearance = radius + static_cast<float>(d.radius);
    if (!d.blocks_movement() || flat_squared(to, d.position) >= clearance * clearance ||
        from.y + height <= d.position.y)
        return to;
    const auto* type = session.decoration_types.at(d.descriptor_id);
    if (type != nullptr && type->sprite_id == 0 && type->name == "Party Start")
        return to;
    const float top =
        type != nullptr && type->height > 0 ? static_cast<float>(type->height) : kMonsterHeight;
    if (from.y >= d.position.y + top)
        return to;
    return push_out_of(to, d.position,
                       std::min(clearance, std::sqrt(flat_squared(from, d.position))));
}

// Include trunks straddling a tile boundary and indoor maps without a
// decoration index. The actor loop uses this only near the party.
[[nodiscard]] inline render::Vec3 slide_scenery(const world::MapSession& session, render::Vec3 from,
                                                render::Vec3 to, float radius, float height) {
    for (const auto& d : session.decorations)
        to = slide_decoration(session, d, from, to, radius, height);
    return to;
}

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_SPATIAL_HPP
