#ifndef STARHAVEN_PRESENTATION_MENUS_HPP
#define STARHAVEN_PRESENTATION_MENUS_HPP

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

#include "core/render/rasterizer.hpp"
#include "game/save_repository.hpp"

namespace starhaven::presentation {

// Plate locations measured by aligning Start00a..d with Title.pcx and
// Resume1..Quit1 with Options at the world viewport origin.
constexpr render::Viewport title_plate(int index) {
    return {482, 9 + index * 62, 135, 45};
}
// Button hit boxes in the 1.2 story screen. The pressed art is 218x40.
constexpr render::Viewport story_button(int index) {
    return {index == 0 ? 74 : 350, 434, 217, 41};
}
constexpr int story_choice_at(int x, int y) {
    if (story_button(0).contains(x, y))
        return 0;
    return story_button(1).contains(x, y) ? 1 : -1;
}

constexpr render::Viewport menu_plate(int index) {
    return {18 + (index % 2) * 224, 160 + (index / 2) * 53, index % 2 == 0 ? 219 : 215, 39};
}
constexpr int plate_at(bool title, int x, int y) {
    for (int i = 0; i < (title ? 4 : 6); ++i)
        if ((title ? title_plate(i) : menu_plate(i)).contains(x, y))
            return i;
    return -1;
}

enum class MenuPage : std::uint8_t { Closed, Main, Settings, NewGame, Load, Save, Quit, Overwrite };
inline constexpr std::array kMenuChoices{
    MenuPage::Closed, MenuPage::Settings, MenuPage::NewGame,
    MenuPage::Load,   MenuPage::Save,     MenuPage::Quit,
};

struct GameMenu {
    MenuPage page = MenuPage::Closed;
    int focus = 0;
    void open() {
        page = MenuPage::Main;
        focus = 0;
    }
    void back() {
        if (page == MenuPage::Overwrite)
            page = MenuPage::Save;
        else
            page = page == MenuPage::Main ? MenuPage::Closed : MenuPage::Main;
    }
    void move(int horizontal, int vertical) {
        focus = ((focus / 2 + vertical + 3) % 3) * 2 + (focus % 2 + horizontal + 2) % 2;
    }
};

// The same seven ruled rows appear at two different offsets. Keep the
// tentative choice separate from the live quick-save slot until success.
struct SlotMenu {
    static constexpr int kRows = 7;
    int selected = 1;
    int first = 1;
    std::string message;

    void select(int slot) {
        selected = (slot - 1 + game::kSaveSlotCount) % game::kSaveSlotCount + 1;
        first = std::clamp(first, selected - kRows + 1, selected);
        message.clear();
    }
    void open(int current) {
        first = 1;
        select(current);
    }
};
struct SlotLayout {
    int x;
    int y;
    explicit constexpr SlotLayout(bool title) : x(title ? 90 : 8), y(title ? 68 : 8) {}
    [[nodiscard]] constexpr render::Viewport row(int i) const {
        return {x + 15, y + 189 + i * 20, 189, 20};
    }
    [[nodiscard]] constexpr render::Viewport up() const { return {x + 207, y + 185, 18, 18}; }
    [[nodiscard]] constexpr render::Viewport down() const { return {x + 207, y + 314, 18, 18}; }
    [[nodiscard]] constexpr render::Viewport accept() const { return {x + 266, y + 296, 65, 32}; }
    [[nodiscard]] constexpr render::Viewport cancel() const { return {x + 366, y + 296, 65, 32}; }
};

}  // namespace starhaven::presentation
#endif
