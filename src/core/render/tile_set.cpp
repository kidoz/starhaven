#include "core/render/tile_set.hpp"

#include <algorithm>
#include <vector>

#include "core/render/terrain_mesh.hpp"

namespace starhaven::render {

namespace {

std::uint8_t to_byte(float linear) {
    return static_cast<std::uint8_t>(std::clamp(linear, 0.0f, 1.0f) * 255.0f);
}

// Only reduce even, opaque tiles. Preserve exact cutout coverage on
// shorelines and leave non-power-of-two edges intact.
Texture reduce(const Texture& source) {
    if (source.width() % 2 != 0 || source.height() % 2 != 0)
        return {};
    const int w = source.width() / 2;
    const int h = source.height() / 2;
    const auto pixels = source.pixels();
    const auto stride = static_cast<std::size_t>(source.width()) * 4;
    std::vector<std::uint8_t> rgba(pixels.size() / 4, 255);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const auto i =
                static_cast<std::size_t>(y) * 2 * stride + static_cast<std::size_t>(x) * 8;
            if (pixels[i + 3] != 255 || pixels[i + 7] != 255 || pixels[i + stride + 3] != 255 ||
                pixels[i + stride + 7] != 255)
                return {};
            const auto dst = (static_cast<std::size_t>(y) * w + x) * 4;
            for (std::size_t c = 0; c < 3; ++c) {
                rgba[dst + c] = static_cast<std::uint8_t>((pixels[i + c] + pixels[i + 4 + c] +
                                                           pixels[i + stride + c] +
                                                           pixels[i + stride + 4 + c] + 2) /
                                                          4);
            }
        }
    Texture result;
    (void)Texture::create(w, h, std::move(rgba), result);
    return result;
}

}  // namespace

bool TileSet::set(std::uint8_t index, Texture texture, bool mipmaps) {
    if (texture.empty()) {
        return false;
    }
    if (tiles_[index].empty()) {
        ++filled_;
    }
    tiles_[index] = std::move(texture);
    auto& levels = levels_[index];
    levels.clear();
    if (mipmaps) {
        auto next = reduce(tiles_[index]);
        while (!next.empty()) {
            levels.push_back(std::move(next));
            next = reduce(levels.back());
        }
    }
    return true;
}

const Texture& TileSet::texture_for(std::uint8_t index) const noexcept {
    return tiles_[index];
}

const Texture& TileSet::texture_for(std::uint8_t index, float projected_width) const noexcept {
    const auto* chosen = &tiles_[index];
    for (const auto& level : levels_[index]) {
        if (static_cast<float>(level.width()) < projected_width)
            break;
        chosen = &level;
    }
    return *chosen;
}

TileSet TileSet::make_placeholder(int tile_px) {
    const int extent = std::max(2, tile_px);
    const int half = extent / 2;

    TileSet set;
    for (std::size_t i = 0; i < kSlotCount; ++i) {
        const auto index = static_cast<std::uint8_t>(i);
        const Vec3Color base = tile_type_color(index);

        std::vector<std::uint8_t> rgba(static_cast<std::size_t>(extent) * extent * 4U);
        for (int y = 0; y < extent; ++y) {
            for (int x = 0; x < extent; ++x) {
                // Two-tone checker: the darker square makes UV errors visible.
                const bool dark = ((x < half) != (y < half));
                const float k = dark ? 0.72f : 1.0f;
                const std::size_t p = (static_cast<std::size_t>(y) * extent + x) * 4U;
                rgba[p + 0] = to_byte(base.r * k);
                rgba[p + 1] = to_byte(base.g * k);
                rgba[p + 2] = to_byte(base.b * k);
                rgba[p + 3] = 255;
            }
        }

        Texture t;
        if (Texture::create(extent, extent, std::move(rgba), t)) {
            set.set(index, std::move(t));
        }
    }
    return set;
}

}  // namespace starhaven::render
