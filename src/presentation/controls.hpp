#ifndef STARHAVEN_PRESENTATION_CONTROLS_HPP
#define STARHAVEN_PRESENTATION_CONTROLS_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string_view>
#include <vector>

#include "core/image/font.hpp"
#include "core/render/rasterizer.hpp"

namespace starhaven::presentation {

// Logical MM6 panel origins, independent of window scaling.
inline constexpr render::Viewport kHudHourglass{536, 0, 42, 24};
inline constexpr render::Viewport kHudMap{468, 0, 172, 142};
inline constexpr render::Viewport kHudSide{468, 141, 172, 339};
inline constexpr render::Viewport kHudStrip{0, 352, 483, 24};
inline constexpr render::Viewport kHudParty{0, 371, 469, 109};
constexpr render::Viewport portrait_bounds(int index) {
    return {22 + 113 * index, kHudParty.y + 9, 59, 79};
}
// The final column is one pixel closer. Both bars share one gold socket.
constexpr render::Viewport gauge_bounds(int index, bool mana) {
    constexpr std::array kOffsets{0, 113, 226, 338};
    if (index < 0 || index >= 4)
        return {};
    return {kOffsets[static_cast<std::size_t>(index)] + (mana ? 102 : 93), 383, 6, 78};
}
constexpr int portrait_at(int x, int y) {
    for (int i = 0; i < 4; ++i)
        if (portrait_bounds(i).contains(x, y))
            return i;
    return -1;
}
inline constexpr std::array<render::Viewport, 2> kFollowers{
    {{491, 149, 64, 74}, {561, 149, 64, 74}},
};
inline constexpr std::array<render::Viewport, 10> kHudButtons{
    {
        {495, 263, 30, 87},
        {527, 263, 30, 87},
        {558, 263, 30, 87},
        {588, 263, 30, 87},
        {491, 399, 30, 61},
        {525, 399, 30, 61},
        {560, 399, 30, 61},
        {594, 399, 30, 61},
        {502, 42, 17, 17},
        {595, 42, 17, 17},
    },
};
constexpr int hud_button_at(int x, int y) {
    for (std::size_t i = 0; i < kHudButtons.size(); ++i)
        if (kHudButtons[i].contains(x, y))
            return static_cast<int>(i);
    return -1;
}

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
    GameMenu,
    Slots,
    Confirmation,
    Other,
};
enum class Action : std::uint8_t {
    Key,
    Member,
    Page,
    Cell,
    Remove,
    Worn,
    RaiseSkill,
    Spell,
    School,
    Stock,
    Speaker,
    Face,
    PreviousFace,
    EditName,
    Attribute,
    Adjust,
    ChooseClass,
    ChooseSkill,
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
