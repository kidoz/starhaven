#ifndef STARHAVEN_APPLICATION_INPUT_ROUTER_HPP
#define STARHAVEN_APPLICATION_INPUT_ROUTER_HPP

#include "game/startup_flow.hpp"
#include "presentation/controls.hpp"
#include "presentation/menus.hpp"
#include <SDL3/SDL_events.h>
#include <cstdint>

namespace starhaven::application {

// The router owns navigation. The application performs I/O and publishes a
// new world only after the requested operation succeeds.
enum class InputResult : std::uint8_t {
    Forward,
    Consumed,
    Fullscreen,
    Smaller,
    Larger,
    TitleNew,
    TitleLoad,
    CreateParty,
    QuickStart,
    SkipStory,
    Credits,
    Quit,
    OpenSlots,
    MenuChoice,
    NewParty,
    BackToTitle,
    LoadSlot,
    SaveSlot,
    Overwrite,
};

struct InputRouter {
    presentation::GameMenu menu;
    presentation::SlotMenu slots;
    int title_focus = -1;
    int story_focus = -1;
    int pressed_choice = -1;
    bool inspecting = false;
    int pointer_x = -1;
    int pointer_y = -1;

    // Pass logical coordinates. A forwarded wheel gesture becomes a key.
    [[nodiscard]] InputResult route(SDL_Event& event, presentation::Panel active,
                                    game::StartupState state, bool script_pending, bool cursor_free,
                                    const presentation::Controls& controls);

private:
    [[nodiscard]] InputResult front_input(const SDL_Event& event, bool story);
    [[nodiscard]] InputResult menu_key(SDL_Keycode key, bool repeat, bool title);
};

[[nodiscard]] bool accepts_panel_key(presentation::Panel panel, SDL_Keycode key);
}  // namespace starhaven::application
#endif
