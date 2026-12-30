#ifndef STARHAVEN_PRESENTATION_ENVIRONMENT_HPP
#define STARHAVEN_PRESENTATION_ENVIRONMENT_HPP

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <vector>

#include "core/render/scene.hpp"
#include "core/world/blv_map.hpp"
#include "core/world/monster_list.hpp"
#include "game/sprites.hpp"

namespace starhaven::presentation {

// Inferred from the gate's apparent width in a 4:3 starting view.
inline constexpr render::Lens kOutdoorLens{47.0f, -20.0f / 344.0f};

// Four horizontal repeats retain the panorama's original display scale.
// Sample the direction of the pixel, so pitch, yaw and the visible horizon
// agree with the camera even in the corners. The poles must never wrap.
[[nodiscard]] inline render::Vec2 sky_uv(render::Vec3 ray) {
    const float azimuth = std::atan2(ray.x, -ray.z);
    // Normalized height gives the horizon equal room above and below,
    // even when a flying camera looks down past the map edge.
    const float height = render::normalize(ray).y;
    const float u = azimuth * (2.0f / render::kPi);
    return {u - std::floor(u), 0.5f - 0.5f * height};
}

// The light records use Z up. Bake the static field once for world
// geometry and sample it at moving sprites' midpoints in renderer space.
[[nodiscard]] inline float irradiance(std::span<const world::BlvLight> lights, render::Vec3 at) {
    float sum = 0;
    for (const auto& light : lights) {
        const render::Vec3 d{
            at.x - static_cast<float>(light.x),
            at.y - static_cast<float>(light.z),
            at.z - static_cast<float>(light.y),
        };
        const float reach = static_cast<float>(light.radius) * 2.0f;
        const float squared = render::dot(d, d);
        if (squared >= reach * reach)
            continue;
        sum += (1 - std::sqrt(squared) / reach) * (static_cast<float>(light.brightness) / 31.0f);
        if (sum >= 1)
            return 1;
    }
    return sum;
}

struct IndoorLighting {
    std::vector<world::BlvLight> lights;
    std::vector<float> vertices;
    std::vector<float> centers;

    // Average incident face samples once per vertex. A shared edge then
    // interpolates identical values on both sides, even on broad floors.
    void smooth(const world::BlvMap& map) {
        std::vector<float> sum(vertices.size());
        std::vector<int> count(vertices.size());
        for (std::size_t i = 0; i < map.faces.size(); ++i) {
            const auto& face = map.faces[i];
            if (face.invisible() || face.vertex_count < 3)
                continue;
            for (const auto id : face.vertex_ids) {
                sum[id] += centers[i];
                ++count[id];
            }
        }
        for (std::size_t i = 0; i < vertices.size(); ++i)
            if (count[i] > 0)
                vertices[i] = 0.75f * vertices[i] + 0.25f * sum[i] / static_cast<float>(count[i]);
    }

    void bake(const world::BlvMap& map) {
        lights = world::extract_lights(map);
        vertices.resize(map.vertices.size());
        for (std::size_t i = 0; i < vertices.size(); ++i) {
            const auto& v = map.vertices[i];
            vertices[i] = irradiance(lights, {
                                                 static_cast<float>(v.x),
                                                 static_cast<float>(v.z),
                                                 static_cast<float>(v.y),
                                             });
        }
        centers.assign(map.faces.size(), 0);
    }
};

// Derived display state. Movement follows actual displacements, so a
// monster pushing into a wall does not walk in place.
struct ActorPose {
    using Kind = world::MonsterAnimation;
    Kind kind = Kind::Count;
    render::Vec3 last{};
    float walking_direction = 0;
    [[nodiscard]] float facing(float intended) const {
        return kind == Kind::Walk ? walking_direction : intended;
    }
    float age = 0;
    std::uint32_t ticks = 0;
    std::uint32_t duration = 0;
    bool advance(Kind reaction, render::Vec3 position, float elapsed, std::size_t actor) {
        if (elapsed == 0 && reaction == Kind::Stand && kind == Kind::Walk)
            return false;
        const auto delta = position - last;
        last = position;
        if (kind != Kind::Count && (reaction == Kind::Stand || reaction == Kind::Walk) &&
            delta.x * delta.x + delta.z * delta.z > 0.0001f) {
            // Collision slides and separation can redirect a step without
            // changing the heading the AI will try on its next move.
            walking_direction = std::atan2(delta.z, delta.x);
            reaction = Kind::Walk;
        }
        const bool changed = reaction != kind;
        const bool restored = kind == Kind::Count && reaction == Kind::Death;
        kind = reaction;
        age = changed ? 0 : age + elapsed;
        if (restored)
            age = static_cast<float>(std::numeric_limits<std::uint16_t>::max()) /
                      static_cast<float>(game::kSpriteTicksPerSecond) +
                  1.0f;
        // Idle and walk cycles have stable, staggered phases. Hits and
        // deaths start at frame zero and hold the final pose.
        ticks = static_cast<std::uint32_t>(age * game::kSpriteTicksPerSecond);
        if (kind == Kind::Stand || kind == Kind::Walk)
            ticks += static_cast<std::uint32_t>(actor * 7);
        return changed;
    }
    [[nodiscard]] std::uint32_t frame() const {
        if ((kind == Kind::Death || kind == Kind::Wince) && duration > 0)
            return std::min(ticks, duration - 1);
        return ticks;
    }
};

// Impact sprites play their entire authored sequence once within the
// visual lifetime, independent of the global animation phase.
inline constexpr float kImpactSeconds = 0.4f;
[[nodiscard]] inline std::uint32_t impact_frame(float seconds, std::uint16_t length) {
    if (length == 0)
        return 0;
    const auto ticks = static_cast<std::uint32_t>(std::clamp(seconds / kImpactSeconds, 0.0f, 1.0f) *
                                                  static_cast<float>(length));
    return std::min(ticks, static_cast<std::uint32_t>(length) - 1U);
}

struct SpriteLighting {
    float scale = 1;
    const IndoorLighting* indoor = nullptr;
    [[nodiscard]] float at(render::Vec3 center) const {
        const float local =
            indoor != nullptr ? 0.45f + 0.65f * irradiance(indoor->lights, center) : 1.0f;
        return std::clamp(local * scale, 0.0f, 1.0f);
    }
};

}  // namespace starhaven::presentation
#endif
