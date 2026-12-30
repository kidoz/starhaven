#include "application/input_router.hpp"
#include <catch2/catch_test_macros.hpp>

using namespace starhaven::application;
using namespace starhaven::presentation;
using starhaven::game::StartupState;

namespace {
SDL_Event key_down(SDL_Keycode key, bool repeat = false) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    event.key.repeat = repeat;
    return event;
}
SDL_Event click(float x, float y) {
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = x;
    event.button.y = y;
    return event;
}
}  // namespace

TEST_CASE("a submitted answer owns the rest of the input batch, even direct pause routes") {
    InputRouter router;
    Controls controls;
    auto submit = key_down(SDLK_RETURN);
    REQUIRE(router.route(submit, Panel::Question, StartupState::Playing, false, true, controls) ==
            InputResult::Forward);
    for (auto event :
         {key_down(SDLK_ESCAPE), click(609, 429), key_down(SDLK_F5), key_down(SDLK_SPACE)}) {
        REQUIRE(router.route(event, Panel::World, StartupState::Playing, true, true, controls) ==
                InputResult::Consumed);
        REQUIRE(router.menu.page == MenuPage::Closed);
    }
    SDL_Event quit{};
    quit.type = SDL_EVENT_QUIT;
    CHECK(router.route(quit, Panel::World, StartupState::Playing, true, true, controls) ==
          InputResult::Forward);
    auto escape = key_down(SDLK_ESCAPE);
    CHECK(router.route(escape, Panel::World, StartupState::Playing, false, true, controls) ==
          InputResult::Consumed);
    CHECK(router.menu.page == MenuPage::Main);
    CHECK(router.route(escape, Panel::GameMenu, StartupState::Playing, false, true, controls) ==
          InputResult::MenuChoice);
    CHECK(router.menu.page == MenuPage::Closed);
}

TEST_CASE("a held confirmation cannot accept a fresh party draft") {
    for (const auto key : {SDLK_RETURN, SDLK_KP_ENTER}) {
        InputRouter router;
        router.menu.open();
        auto new_game = key_down(SDLK_N);
        REQUIRE(router.route(new_game, Panel::GameMenu, StartupState::Playing, false, false, {}) ==
                InputResult::MenuChoice);
        REQUIRE(router.menu.page == MenuPage::NewGame);
        auto confirm = key_down(key);
        REQUIRE(router.route(confirm, Panel::Confirmation, StartupState::Playing, false, false,
                             {}) == InputResult::NewParty);
        REQUIRE(router.menu.page == MenuPage::Main);
        auto held = key_down(key, true);
        CHECK(router.route(held, Panel::Creation, StartupState::PartyCreation, false, false, {}) ==
              InputResult::Consumed);
        CHECK(router.route(confirm, Panel::Creation, StartupState::PartyCreation, false, false,
                           {}) == InputResult::Forward);
        CHECK(router.route(confirm, Panel::Other, StartupState::LoadingWorld, false, false, {}) ==
              InputResult::Consumed);
    }
}

TEST_CASE("slot navigation repeats, activation requires a fresh input and the painted owner") {
    InputRouter router;
    Controls controls;
    controls.reset(Panel::Slots);
    controls.add({20, 20, 25, 25}, {Action::Confirm});
    auto select = key_down(SDLK_UP, true);
    auto accept = click(25, 25);
    auto held = key_down(SDLK_RETURN, true);
    router.menu.page = MenuPage::Save;
    CHECK(router.route(select, Panel::Slots, StartupState::Playing, false, true, controls) ==
          InputResult::Consumed);
    CHECK(router.slots.selected == 9);
    CHECK(router.route(held, Panel::Slots, StartupState::Playing, false, true, controls) ==
          InputResult::Consumed);
    CHECK(router.route(accept, Panel::Slots, StartupState::Playing, false, true, controls) ==
          InputResult::SaveSlot);
    router.menu.page = MenuPage::Overwrite;
    CHECK(router.route(accept, Panel::Confirmation, StartupState::Playing, false, true, controls) ==
          InputResult::Consumed);
    CHECK(router.route(held, Panel::Confirmation, StartupState::Playing, false, true, controls) ==
          InputResult::Consumed);
    auto no = key_down(SDLK_N);
    CHECK(router.route(no, Panel::Confirmation, StartupState::Playing, false, true, controls) ==
          InputResult::Consumed);
    CHECK(router.menu.page == MenuPage::Save);
}

TEST_CASE("inspection follows the held right button only in the world", "[input]") {
    InputRouter router;
    auto right = click(77, 102);
    right.button.button = SDL_BUTTON_RIGHT;
    auto route = [&](SDL_Event event, Panel panel = Panel::World) {
        (void)router.route(event, panel, StartupState::Playing, false, true, {});
    };
    route(right);
    CHECK(router.inspecting);
    CHECK(router.pointer_x == 77);
    CHECK(router.pointer_y == 102);
    auto release = right;
    release.type = SDL_EVENT_MOUSE_BUTTON_UP;
    route(release);
    CHECK_FALSE(router.inspecting);
    route(right);
    route(key_down(SDLK_M), Panel::Map);
    CHECK_FALSE(router.inspecting);
    route(right);
    SDL_Event focus{};
    focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    route(focus);
    CHECK_FALSE(router.inspecting);
}
