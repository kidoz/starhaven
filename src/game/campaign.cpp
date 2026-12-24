#include "game/game_session.hpp"

#include <algorithm>
#include <limits>

#include "game/travel.hpp"

namespace starhaven::game {

void GameSession::arrive_at_start() {
    camera.position = session.spawn;
    if (session.outdoor()) {
        // Use the authored arrival point, including elevated platforms. A
        // district without a marker gets the nearest dry cell to the centre.
        const auto start =
            std::ranges::find(session.decorations, "Party Start", &world::SessionDecoration::name);
        if (start != session.decorations.end()) {
            camera.position = start->position;
        } else {
            constexpr std::size_t kDim = world::OdmTerrain::kGridDim;
            constexpr render::TerrainScale kScale{};
            float best = std::numeric_limits<float>::max();
            for (std::size_t row = 0; row < kDim - 1; ++row) {
                for (std::size_t col = 0; col < kDim - 1; ++col) {
                    const auto tile = session.terrain.tilemap[row * kDim + col];
                    if (session.water_tile[tile])
                        continue;
                    const float x =
                        (static_cast<float>(col) + 0.5f) * kScale.cell_size - kScale.origin();
                    const float z =
                        kScale.origin() - (static_cast<float>(row) + 0.5f) * kScale.cell_size;
                    const float distance = x * x + z * z;
                    if (distance < best) {
                        camera.position = {x, 0, z};
                        best = distance;
                    }
                }
            }
        }
        camera.position.y = std::max(
            camera.position.y, session.terrain_height_at(camera.position.x, camera.position.z));
    }
    camera.position.y += kEyeHeight;
    camera.pitch = 0;
    fall_speed = 0;
}

}  // namespace starhaven::game
