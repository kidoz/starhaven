#ifndef STARHAVEN_GAME_TEXT_HPP
#define STARHAVEN_GAME_TEXT_HPP

// Drawing the game's own bitmap fonts into the framebuffer. The font stores
// three pixel values — background, body, outline — and says nothing about what
// colours they are, so the caller chooses. See docs/formats/font.md.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/image/font.hpp"
#include "core/render/color.hpp"
#include "core/render/rasterizer.hpp"

namespace starhaven::game {

// Wrap in bitmap pixels. Preserve explicit line breaks, split long words only
// between UTF-8 characters and signal overflow on the last available line.
inline std::vector<std::string> wrap_text(const image::Font& font, std::string_view text, int width,
                                          int rows) {
    std::vector<std::string> lines;
    if (width <= 0 || rows <= 0)
        return lines;
    const auto trim = [&] {
        while (!text.empty() && (text.front() == ' ' || text.front() == '\r'))
            text.remove_prefix(1);
    };
    trim();
    while (!text.empty() && lines.size() < static_cast<std::size_t>(rows)) {
        std::size_t end = 0;
        std::size_t space = std::string_view::npos;
        int used = 0;
        while (end < text.size() && text[end] != '\n') {
            if (text[end] == ' ')
                space = end;
            auto next = end + 1;
            while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xc0U) == 0x80U)
                ++next;
            used += font.text_width(text.substr(end, next - end));
            if (used > width) {
                if (space != std::string_view::npos)
                    end = space;
                break;
            }
            end = next;
        }
        lines.emplace_back(text.substr(0, end));
        text.remove_prefix(end);
        if (text.starts_with('\n'))
            text.remove_prefix(1);
        else if (end == 0)
            break;
        trim();
    }
    if (!text.empty()) {
        auto& last = lines.back();
        while (!last.empty() && font.text_width(last) + font.text_width("...") > width) {
            auto cut = last.size() - 1;
            while (cut > 0 && (static_cast<unsigned char>(last[cut]) & 0xc0U) == 0x80U)
                --cut;
            last.resize(cut);
        }
        while (last.ends_with(' '))
            last.pop_back();
        if (font.text_width("...") <= width)
            last += "...";
    }
    return lines;
}

inline std::string fit_text(const image::Font& font, std::string_view text, int width) {
    const auto lines = wrap_text(font, text, width, 1);
    return lines.empty() ? std::string{} : lines.front();
}

// Draw `text` with its top-left corner at (x, y). Returns the pen's final x,
// so callers can chain runs. Pixels outside the framebuffer are dropped.
inline int draw_text(render::Framebuffer& fb, const image::Font& font, int x, int y,
                     std::string_view text, render::Color body, render::Color outline) {
    const auto pixels = fb.color();
    const int width = fb.width();
    const int height = fb.height();

    auto put = [&](int px, int py, render::Color c) {
        if (px < 0 || py < 0 || px >= width || py >= height) {
            return;
        }
        const auto i = (static_cast<std::size_t>(py) * static_cast<std::size_t>(width) +
                        static_cast<std::size_t>(px)) *
                       4;
        pixels[i] = c.r;
        pixels[i + 1] = c.g;
        pixels[i + 2] = c.b;
        pixels[i + 3] = 255;
    };

    int pen = x;
    for (const char ch : text) {
        const image::FontGlyph* g = font.glyph(static_cast<std::uint8_t>(ch));
        if (g == nullptr) {
            continue;
        }
        const int left = pen + g->left_spacing;
        for (int row = 0; row < font.height(); ++row) {
            for (int col = 0; col < g->width; ++col) {
                const std::uint8_t v =
                    g->pixels[static_cast<std::size_t>(row) * static_cast<std::size_t>(g->width) +
                              static_cast<std::size_t>(col)];
                if (v == image::kFontPixelBody) {
                    put(left + col, y + row, body);
                } else if (v == image::kFontPixelOutline) {
                    put(left + col, y + row, outline);
                }
            }
        }
        pen += g->advance();
    }
    return pen;
}

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_TEXT_HPP
