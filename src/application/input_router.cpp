#include "application/input_router.hpp"
#include <algorithm>
#include <array>
#include <span>

namespace starhaven::application {
using namespace presentation;
namespace {
int menu_choice(SDL_Keycode key, int focus, std::span<const SDL_Keycode> shortcuts) {
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
        return focus;
    const auto it = std::ranges::find(shortcuts, key);
    if (it == shortcuts.end())
        return -1;
    return static_cast<int>(it - shortcuts.begin());
}

}  // namespace

// These panels share the gameplay dispatcher. Accept only shortcuts that
// belong to the visible panel, including keys synthesized by its controls.
bool accepts_panel_key(Panel panel, SDL_Keycode key) {
    const bool page = key == SDLK_LEFT || key == SDLK_RIGHT;
    const bool number = key >= SDLK_1 && key <= SDLK_9;
    if (key == SDLK_F5 || key == SDLK_F6 || key == SDLK_F9)
        return true;
    switch (panel) {
    case Panel::Directory:
        return key == SDLK_TAB || page || number;
    case Panel::Journal:
        return key == SDLK_J || key == SDLK_N || key == SDLK_Q || page;
    case Panel::Map:
        return key == SDLK_M;
    case Panel::Calendar:
        return false;
    case Panel::Rest:
        return number && key <= SDLK_3;
    case Panel::Portal:
    case Panel::Beacon:
        return number;
    case Panel::Talk:
        return page || number || key == SDLK_T || key == SDLK_B || key == SDLK_H;
    case Panel::Counter:
        return page || number || key == SDLK_UP || key == SDLK_DOWN || key == SDLK_RETURN ||
               key == SDLK_KP_ENTER || key == SDLK_B || key == SDLK_T || key == SDLK_I ||
               key == SDLK_S || key == SDLK_F || key == SDLK_Y || key == SDLK_J;
    case Panel::Sheet:
        return page || number || key == SDLK_C || key == SDLK_I;
    case Panel::Pack:
        return page || number || key == SDLK_UP || key == SDLK_DOWN || key == SDLK_C ||
               key == SDLK_I || key == SDLK_S || key == SDLK_E || key == SDLK_M || key == SDLK_U;
    default:
        return true;
    }
}

InputResult InputRouter::front_input(const SDL_Event& event, bool story) {
    using enum InputResult;
    constexpr std::array kTitleActions{TitleNew, TitleLoad, Credits, Quit};
    constexpr std::array<SDL_Keycode, 4> kTitleKeys{SDLK_N, SDLK_L, SDLK_C, SDLK_ESCAPE};
    constexpr std::array<SDL_Keycode, 2> kStoryKeys{SDLK_C, SDLK_Q};
    int& focus = story ? story_focus : title_focus;
    const int count = story ? 2 : 4;
    const auto hit = [&](float x, float y) {
        const int px = static_cast<int>(x);
        const int py = static_cast<int>(y);
        return story ? story_choice_at(px, py) : plate_at(true, px, py);
    };

    int chosen = -1;
    if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE || event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        pressed_choice = focus = -1;
    } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
        focus = hit(event.motion.x, event.motion.y);
    } else if (event.type == SDL_EVENT_KEY_DOWN) {
        pressed_choice = -1;
        const auto key = event.key.key;
        if (key == SDLK_LEFT || key == SDLK_UP) {
            focus = focus < 0 ? count - 1 : (focus + count - 1) % count;
        } else if (key == SDLK_RIGHT || key == SDLK_DOWN) {
            focus = (focus + 1) % count;
        } else if (!event.key.repeat) {
            if (story && key == SDLK_ESCAPE)
                return BackToTitle;
            if (story && key == SDLK_SPACE)
                return SkipStory;
            chosen = story ? menu_choice(key, std::max(focus, 0), kStoryKeys)
                           : menu_choice(key, std::max(focus, 0), kTitleKeys);
        }
    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
               event.button.button == SDL_BUTTON_LEFT) {
        pressed_choice = focus = hit(event.button.x, event.button.y);
    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT) {
        focus = hit(event.button.x, event.button.y);
        if (focus == pressed_choice)
            chosen = focus;
        pressed_choice = -1;
    }
    if (chosen < 0)
        return Consumed;
    focus = chosen;
    if (story)
        return chosen == 0 ? CreateParty : QuickStart;
    story_focus = -1;
    return kTitleActions[static_cast<std::size_t>(chosen)];
}

InputResult InputRouter::menu_key(SDL_Keycode key, bool repeat, bool title) {
    using enum InputResult;
    const bool enter = key == SDLK_RETURN || key == SDLK_KP_ENTER;
    if (title || menu.page == MenuPage::Load || menu.page == MenuPage::Save) {
        if (key == SDLK_UP || key == SDLK_LEFT) {
            slots.select(slots.selected - 1);
        } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
            slots.select(slots.selected + 1);
        } else if (key >= SDLK_1 && key <= SDLK_9) {
            slots.select(static_cast<int>(key - SDLK_1) + 1);
        } else if (!repeat && key == SDLK_ESCAPE) {
            if (title)
                return BackToTitle;
            menu.back();
        } else if (!repeat && enter) {
            return !title && menu.page == MenuPage::Save ? SaveSlot : LoadSlot;
        }
        return Consumed;
    }
    if (menu.page == MenuPage::Main) {
        if (key == SDLK_LEFT || key == SDLK_RIGHT) {
            menu.move(1, 0);
        } else if (key == SDLK_UP || key == SDLK_DOWN) {
            menu.move(0, key == SDLK_UP ? -1 : 1);
        } else if (!repeat) {
            constexpr std::array<SDL_Keycode, 6> kKeys{
                SDLK_R, SDLK_C, SDLK_N, SDLK_L, SDLK_S, SDLK_Q,
            };
            int choice = menu_choice(key, menu.focus, kKeys);
            if (key == SDLK_ESCAPE)
                choice = 0;
            else if (key >= SDLK_1 && key <= SDLK_6)
                choice = static_cast<int>(key - SDLK_1);
            if (choice >= 0) {
                menu.focus = choice;
                menu.page = kMenuChoices[static_cast<std::size_t>(choice)];
                return menu.page == MenuPage::Save || menu.page == MenuPage::Load ? OpenSlots
                                                                                  : MenuChoice;
            }
        }
        return Consumed;
    }
    if (repeat)
        return Consumed;
    if (menu.page == MenuPage::Settings) {
        if (key == SDLK_ESCAPE || enter)
            menu.back();
    } else if (key == SDLK_ESCAPE || key == SDLK_N) {
        menu.back();
    } else if (key == SDLK_Y || enter) {
        if (menu.page == MenuPage::Quit)
            return Quit;
        if (menu.page == MenuPage::Overwrite)
            return Overwrite;
        if (menu.page == MenuPage::NewGame) {
            menu.back();
            return NewParty;
        }
    }
    return Consumed;
}

InputResult InputRouter::route(SDL_Event& event, Panel active, game::StartupState state,
                               bool script_pending, bool cursor_free, const Controls& controls) {
    using enum InputResult;
    using State = game::StartupState;
    if (active != Panel::World || event.type == SDL_EVENT_WINDOW_FOCUS_LOST ||
        event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE ||
        (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_RIGHT))
        inspecting = false;
    if (event.type == SDL_EVENT_QUIT)
        return Forward;
    // A submitted answer already cleared the question. Until its continuation
    // runs, even a direct HUD click must not be allowed to pause the world.
    if (state == State::Credits) {
        const bool skip = (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) ||
                          event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        return skip ? Forward : Consumed;
    }
    if (state == State::PartyCreation && event.type == SDL_EVENT_KEY_DOWN && event.key.repeat &&
        (event.key.key == SDLK_C || event.key.key == SDLK_N || event.key.key == SDLK_F))
        return Consumed;
    if (script_pending || state == State::LoadingWorld)
        return Consumed;
    if (event.type == SDL_EVENT_KEY_DOWN) {
        const auto key = event.key.key;
        if (event.key.repeat && (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER))
            return Consumed;
        if (key == SDLK_F11 && !event.key.repeat && active != Panel::Message)
            return Fullscreen;
        if (active == Panel::World && key == SDLK_ESCAPE) {
            menu.open();
            return Consumed;
        }
    }
    if (active == Panel::World && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event.button.button == SDL_BUTTON_RIGHT)
        inspecting = true;
    if (active != Panel::World || !cursor_free || event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        pointer_x = -1;
        pointer_y = -1;
    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        pointer_x = static_cast<int>(event.button.x);
        pointer_y = static_cast<int>(event.button.y);
    } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
        pointer_x = static_cast<int>(event.motion.x);
        pointer_y = static_cast<int>(event.motion.y);
    }
    if (state == State::Title || state == State::Story)
        return front_input(event, state == State::Story);
    if (event.type == SDL_EVENT_MOUSE_MOTION && active == Panel::GameMenu) {
        const int hovered =
            plate_at(false, static_cast<int>(event.motion.x), static_cast<int>(event.motion.y));
        if (hovered >= 0)
            menu.focus = hovered;
        return Consumed;
    }
    if (event.type == SDL_EVENT_MOUSE_WHEEL && event.wheel.y != 0) {
        const bool up = event.wheel.y > 0;
        SDL_Keycode key = SDLK_UNKNOWN;
        if (active == Panel::Message || active == Panel::Book || active == Panel::Slots)
            key = up ? SDLK_UP : SDLK_DOWN;
        else if (active == Panel::Journal || active == Panel::Directory || active == Panel::Sheet ||
                 active == Panel::Talk)
            key = up ? SDLK_LEFT : SDLK_RIGHT;
        if (key != SDLK_UNKNOWN) {
            event = {};
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key = key;
        }
    }
    if (active != Panel::Slots && active != Panel::Options && active != Panel::GameMenu &&
        active != Panel::Confirmation)
        return Forward;
    const bool title = state == State::SaveSelection;
    if (event.type == SDL_EVENT_KEY_DOWN)
        return menu_key(event.key.key, event.key.repeat, title);
    if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN)
        return Consumed;
    if (event.button.button == SDL_BUTTON_RIGHT)
        return menu_key(SDLK_ESCAPE, false, title);
    if (event.button.button != SDL_BUTTON_LEFT || event.button.x < 0 || event.button.y < 0)
        return Consumed;
    const auto cmd =
        controls.hit(active, static_cast<int>(event.button.x), static_cast<int>(event.button.y));
    if (!cmd)
        return Consumed;
    switch (cmd->action) {
    case Action::Scale:
        return cmd->value < 0 ? Smaller : Larger;
    case Action::Fullscreen:
        return Fullscreen;
    case Action::Key:
        return menu_key(static_cast<SDL_Keycode>(cmd->value), false, title);
    case Action::Previous:
        return menu_key(SDLK_LEFT, false, title);
    case Action::Next:
        return menu_key(SDLK_RIGHT, false, title);
    case Action::Confirm:
        return menu_key(SDLK_RETURN, false, title);
    case Action::Close:
        return menu_key(SDLK_ESCAPE, false, title);
    default:
        return Consumed;
    }
}
}  // namespace starhaven::application
