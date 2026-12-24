#ifndef STARHAVEN_GAME_PLAYER_HPP
#define STARHAVEN_GAME_PLAYER_HPP

// The player's proportions and how they move. These are engine policy rather
// than decoded facts — the numbers are chosen to feel right, not read from the
// game — so they live apart from the format parsers.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

#include "core/platform/paths.hpp"
#include "core/render/scene.hpp"
#include "core/world/collision.hpp"
#include "game/spatial.hpp"

namespace starhaven::game {

// How fast the feet rise onto a ledge, in units per second. A 96-unit step
// takes about a sixth of a second, which reads as a step rather than a jump.
inline constexpr float kStepRate = 600.0f;

// The body is swept in pieces no longer than this, so a fast step cannot pass
// through a thin wall between two collision tests. Half a body radius means a
// wall is tested at least twice while the body crosses it.
inline constexpr float kSweepStep = kBodyRadius * 0.5f;
inline constexpr float kGravity = -2400.0f;  // units per second squared
inline constexpr float kMouseSensitivity = 0.0025f;
inline constexpr float kLookSpeed = 1.5f;  // radians per second, arrow keys

// A capture taken on the first frame shows the camera before gravity has
// settled it, which misrepresents where the player actually stands.
inline constexpr int kSettleFrames = 90;

// Where the player wants to go this frame, before collision.
struct MoveInput {
    bool forward = false, back = false, left = false, right = false;
    bool up = false, down = false;  // only used while flying
    float speed = 400.0f;
    float dt = 1.0f / 60.0f;
};

inline constexpr auto kNoObstacles = [](render::Vec3, render::Vec3 to) { return to; };

// Advance the camera. When `fly` is set the camera moves freely; otherwise the
// body is slid against the world and pulled down by gravity.
//
// `ground_extra` lets the outdoor walker add its heightfield, which is not part
// of the collision polygons. Indoor maps supply no heightfield.
template <typename GroundFn, typename ObstacleFn = decltype(kNoObstacles)>
void step_player(render::Camera& camera, float& fall_speed, bool fly, const MoveInput& in,
                 const world::CollisionWorld& collision, GroundFn ground_extra,
                 ObstacleFn obstacles = kNoObstacles) {
    const render::Vec3 flat = camera.forward_flat();
    const render::Vec3 side = camera.right();

    render::Vec3 wish = camera.position;
    const float step = in.speed * in.dt;
    if (in.forward)
        wish = wish + flat * step;
    if (in.back)
        wish = wish - flat * step;
    if (in.left)
        wish = wish - side * step;
    if (in.right)
        wish = wish + side * step;

    if (fly) {
        if (in.down)
            wish.y -= step;
        if (in.up)
            wish.y += step;
        camera.position = wish;
        return;
    }

    // Collide the body, not the eye: feet sit one eye height below the camera.
    const render::Vec3 feet_from{camera.position.x, camera.position.y - kEyeHeight,
                                 camera.position.z};
    const render::Vec3 feet_to{wish.x, wish.y - kEyeHeight, wish.z};

    // Check each piece against the terrain as well as solid objects. Bound
    // the rise from the actual feet so a sustained ascent cannot leave the
    // eye underground while the camera is catching up.
    const std::optional<float> ground_here = ground_extra(feet_from.x, feet_from.z);
    const float rise_limit = std::max(feet_from.y + kStepHeight, ground_here.value_or(feet_from.y));
    const auto delta = feet_to - feet_from;
    const int pieces =
        std::max(1, static_cast<int>(std::ceil(std::hypot(delta.x, delta.z) / kSweepStep)));
    const auto stride = delta * (1.0f / static_cast<float>(pieces));
    render::Vec3 feet = feet_from;
    for (int i = 0; i < pieces; ++i) {
        const auto attempt = [&](float dx, float dz) {
            render::Vec3 to{feet.x + dx, feet.y, feet.z + dz};
            to = obstacles(feet, to);
            to = collision.slide(feet, to, kBodyRadius, kBodyHeight);
            const std::optional<float> terrain = ground_extra(to.x, to.z);
            if (terrain && *terrain > rise_limit)
                return false;
            feet = to;
            return true;
        };
        if (attempt(stride.x, stride.z))
            continue;
        if (stride.x != 0 && stride.z != 0 && !attempt(stride.x, 0))
            attempt(0, stride.z);
    }

    fall_speed += kGravity * in.dt;
    feet.y += fall_speed * in.dt;

    // A dungeon can extend below zero. Only outdoor terrain competes
    // with its polygon floors. Keep the last height over gaps in the mesh.
    const std::optional<float> terrain = ground_extra(feet.x, feet.z);
    float ground = terrain.value_or(feet_from.y);
    float from_polygons = 0.0f;
    if (collision.floor_below({feet.x, feet_from.y + kStepHeight, feet.z}, from_polygons)) {
        ground = terrain ? std::max(*terrain, from_polygons) : from_polygons;
    }
    if (feet.y <= ground) {
        // Rise onto the surface at a limited rate rather than snapping, so a
        // stair does not jolt the view. Falling is unaffected: gravity has
        // already moved the feet down this frame, and this only ever moves
        // them up.
        feet.y = std::min(ground, std::max(feet.y, feet_from.y) + kStepRate * in.dt);
        fall_speed = 0.0f;
    }
    camera.position = {feet.x, feet.y + kEyeHeight, feet.z};
}

// Parse "a,b,c" into up to `max_count` floats; returns how many were read.
inline int parse_floats(const std::string& text, float* out, int max_count) {
    int n = 0;
    std::size_t pos = 0;
    while (n < max_count && pos <= text.size()) {
        const std::size_t comma = text.find(',', pos);
        const std::string field = text.substr(pos, comma - pos);
        if (field.empty())
            break;
        out[n++] = std::strtof(field.c_str(), nullptr);
        if (comma == std::string::npos)
            break;
        pos = comma + 1;
    }
    return n;
}

// Locate Games.lod under the configured installation.
inline std::filesystem::path resolve_games_lod() {
    namespace fs = std::filesystem;
    if (auto install = platform::install_from_env()) {
        fs::path p = *install / "data" / "Games.lod";
        if (fs::exists(p)) {
            return p;
        }
    }
    return "data/Games.lod";
}

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_PLAYER_HPP
