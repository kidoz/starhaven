#ifndef STARHAVEN_PRESENTATION_ENVIRONMENT_HPP
#define STARHAVEN_PRESENTATION_ENVIRONMENT_HPP

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

#include "core/render/math3d.hpp"
#include "core/world/blv_map.hpp"

namespace starhaven::presentation {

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
