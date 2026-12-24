#ifndef STARHAVEN_PRESENTATION_CONTROLS_HPP
#define STARHAVEN_PRESENTATION_CONTROLS_HPP

#include <cstdint>
#include <optional>
#include <ranges>
#include <string_view>
#include <vector>

#include "core/image/font.hpp"
#include "core/render/rasterizer.hpp"

namespace starhaven::presentation {

// Regions belong to the last painted panel. A click dispatches at most one
// command, in reverse paint order, in logical framebuffer coordinates.
enum class Panel : std::uint8_t {
    World,
    Creation,
    Sheet,
    Pack,
    Book,
    Counter,
    Talk,
    Journal,
    Directory,
    Map,
    Calendar,
    Rest,
    Chest,
    Question,
    Travel,
    Victory,
    Portal,
    Beacon,
    Message,
    Options,
    Other,
};
enum class Action : std::uint8_t {
    Key,
    Member,
    Page,
    Cell,
    Remove,
    Spell,
    School,
    Stock,
    Speaker,
    Face,
    PreviousFace,
    Previous,
    Next,
    Close,
    Confirm,
    Scale,
    Fullscreen,
    Directory,
};
struct Command {
    Action action;
    int value = 0;
};
struct Controls {
    struct Region {
        render::Viewport bounds;
        Command command;
    };
    Panel owner = Panel::Other;
    std::vector<Region> zones;
    void reset(Panel panel) {
        owner = panel;
        zones.clear();
    }
    void add(render::Viewport bounds, Command command) { zones.push_back({bounds, command}); }
    [[nodiscard]] std::optional<Command> hit(Panel panel, int x, int y) const {
        if (panel != owner || x < 0 || y < 0 || x >= 640 || y >= 480)
            return std::nullopt;
        for (const auto& region : zones | std::views::reverse)
            if (region.bounds.contains(x, y))
                return region.command;
        return std::nullopt;
    }
    void button(render::Framebuffer& fb, const image::Font& font, render::Viewport bounds,
                std::string_view label, Command command, bool selected = false);
    void members(render::Framebuffer& fb, const image::Font& font, int x, int y, int current);
};
}  // namespace starhaven::presentation
#endif
