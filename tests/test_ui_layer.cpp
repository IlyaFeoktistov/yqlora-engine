#include <doctest/doctest.h>

#include <yqlora/ui/UiLayer.hpp>

#include <SDL3/SDL.h>

using namespace yqlora;

namespace {

SDL_Event eventOf(SDL_EventType type)
{
    SDL_Event event{};
    event.type = type;

    return event;
}

} // namespace

TEST_CASE("Interface layer: while the game holds the mouse, presses and the wheel do not reach the interface")
{
    // Нажатие ушло бы в интерфейс щелчком мимо окон и сняло бы фокус с окна игры.
    CHECK_FALSE(forwardsToInterface(eventOf(SDL_EVENT_MOUSE_BUTTON_DOWN), true));
    CHECK_FALSE(forwardsToInterface(eventOf(SDL_EVENT_MOUSE_WHEEL), true));
    // Отпускание доходит: кнопка, нажатая до захвата, не залипает.
    CHECK(forwardsToInterface(eventOf(SDL_EVENT_MOUSE_BUTTON_UP), true));
    CHECK(forwardsToInterface(eventOf(SDL_EVENT_KEY_DOWN), true));
    // Мышь у интерфейса - всё как есть.
    CHECK(forwardsToInterface(eventOf(SDL_EVENT_MOUSE_BUTTON_DOWN), false));
    CHECK(forwardsToInterface(eventOf(SDL_EVENT_MOUSE_WHEEL), false));
}
