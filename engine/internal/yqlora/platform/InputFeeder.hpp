#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/input/Input.hpp"

#include <string_view>

namespace yqlora {

class InputSettings;
struct InputAction;

// Единственный, кто пишет в Input: окно передаёт сюда события ОС.
// Отдельный класс нужен, чтобы запись не попала в публичный API игры.
class YQLORA_API InputFeeder {
public:
    explicit InputFeeder(Input& input)
        : m_input(input)
    {
    }

    const Input& input() const
    {
        return m_input;
    }

    // Начало кадра: сбрасывает всё, что относится только к прошлому кадру.
    void beginFrame();

    void keyDown(Key key);
    void keyUp(Key key);
    // Автоповтор зажатой клавиши.
    void keyRepeated(Key key);
    void mouseButtonDown(MouseButton button);
    void mouseButtonUp(MouseButton button);
    void mouseMoved(const Vec2& position, const Vec2& delta);
    void wheelScrolled(float delta);
    // Ввод текста окна (SDL_EVENT_TEXT_INPUT), UTF-8.
    void textEntered(std::string_view text);
    // Курсор в других координатах: окно игры внутри редактора отсчитывает
    // его от своего угла.
    void setMousePosition(const Vec2& position)
    {
        m_input.m_mousePosition = position;
    }

    // Геймпад игрока подключили или отключили; при отключении всё отпускается.
    void gamepadConnected(bool connected, GamepadStyle style = GamepadStyle::Xbox);
    void gamepadButtonDown(GamepadButton button);
    void gamepadButtonUp(GamepadButton button);
    // value - как есть от устройства: стик от -1 до 1 (вверх и вправо - плюс),
    // курок от 0 до 1. Мёртвая зона применяется здесь.
    void gamepadAxisMoved(GamepadAxis axis, float value);

    // После событий кадра: состояние действий из сырого ввода по настройкам.
    // Нажатие и отпускание действия - по смене состояния с прошлого кадра.
    void updateActions(const InputSettings& settings);

    // Интерфейс игрока забирает элемент управления, колесо или текст до
    // конца кадра: Input их больше не показывает. Действия пересчитывает
    // refreshActions.
    void take(Key key);
    void take(MouseButton button);
    void take(GamepadButton button);
    void takeWheel();
    void takeText();

    // Действия заново, без забранного интерфейсом, в том же кадре: нажатие
    // забранной кнопкой не случается, а то, что было зажато до кадра,
    // отпускается.
    void refreshActions(const InputSettings& settings);

    // Окно потеряло фокус: отпускаем всё, иначе клавиша, отпущенная
    // в другом окне, так и осталась бы зажатой.
    void releaseAll();

private:
    // Состояние действия из нынешнего ввода; wasDown - было ли оно зажато в прошлом кадре.
    Input::ActionState actionState(const InputAction& action, bool wasDown) const;

    Input& m_input;
};

} // namespace yqlora
