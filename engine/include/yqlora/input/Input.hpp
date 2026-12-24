#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/input/Key.hpp"
#include "yqlora/math/Math.hpp"

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace yqlora {

// Состояние клавиатуры и мыши на текущий кадр и действия ввода из настроек
// проекта (раздел Input). Только для чтения: заполняет его платформа, пока
// обрабатывает события окна, а глушит действия стек контекстов ввода
// (InputContext).
class YQLORA_API Input {
public:
    // Клавиша зажата сейчас.
    bool isKeyDown(Key key) const;
    // Клавиша нажата или отпущена в этом кадре.
    bool wasKeyPressed(Key key) const;
    bool wasKeyReleased(Key key) const;
    // Нажата или повторилась, пока зажата (автоповтор системы): так
    // текстовое поле стирает и двигает каретку, пока клавиша держится.
    bool wasKeyTyped(Key key) const;

    bool isMouseButtonDown(MouseButton button) const;
    bool wasMouseButtonPressed(MouseButton button) const;
    bool wasMouseButtonReleased(MouseButton button) const;

    // В этом кадре нажата любая клавиша, кнопка мыши или кнопка геймпада:
    // "нажмите что угодно", пропуск заставки.
    bool wasAnythingPressed() const;

    // Текст, набранный за кадр (UTF-8): с раскладкой и IME, чего по клавишам
    // не узнать. Приходит, только пока окно принимает ввод текста.
    const std::string& text() const;

    // Интерфейс игрока забрал в этом кадре щелчок, колесо, клавиши или
    // текст: они не видны ни здесь, ни в действиях, чтобы щелчок по кнопке
    // меню не стрелял в игре.
    bool consumedByUi() const;

    // Положение курсора в окне, в точках, от левого верхнего угла.
    Vec2 mousePosition() const;
    // Насколько сдвинулась мышь за кадр. Работает и при захваченном курсоре.
    Vec2 mouseDelta() const;
    // Прокрутка колеса за кадр: больше нуля - от себя.
    float wheelDelta() const;

    // Геймпад игрока: первый подключённый. Без геймпада ничего не нажато.
    bool gamepadConnected() const
    {
        return m_gamepadConnected;
    }

    // Как подписаны кнопки этого геймпада (для подсказок и меню).
    GamepadStyle gamepadStyle() const
    {
        return m_gamepadStyle;
    }

    bool isGamepadButtonDown(GamepadButton button) const;
    bool wasGamepadButtonPressed(GamepadButton button) const;
    bool wasGamepadButtonReleased(GamepadButton button) const;
    // Уже за вычетом мёртвой зоны: стик в покое даёт ровно 0.
    float gamepadAxis(GamepadAxis axis) const;

    // Действия по имени (см. InputSettings). Неизвестное действие не нажато
    // и даёт 0, заглушённое (isActionMuted) - тоже.
    bool isActionDown(std::string_view action) const;
    bool wasActionPressed(std::string_view action) const;
    bool wasActionReleased(std::string_view action) const;
    // Ось: от -1 до 1. Кнопка: 1, пока зажата, иначе 0.
    float actionValue(std::string_view action) const;
    // Части оси по видам элементов управления. Отклонение (клавиши, стики, курки, от -1
    // до 1) держится, пока его держат, поэтому его умножают на время кадра;
    // сдвиг (мышь) уже за кадр. Обзор, который сложил бы их в одно число,
    // поворачивался бы стиком быстрее при большей частоте кадров.
    float actionRate(std::string_view action) const;
    float actionDelta(std::string_view action) const;

    // Стек контекстов ввода не пускает группу действия в этом кадре.
    bool isActionMuted(std::string_view action) const;
    // Стек пускает группу в этом кадре. Без контекстов пущены все группы;
    // пустая группа пущена всегда.
    bool isGroupActive(std::string_view group) const;

private:
    friend class InputFeeder;
    friend class InputContexts;

    static constexpr std::size_t kKeyCount = static_cast<std::size_t>(Key::Count);
    static constexpr std::size_t kButtonCount = static_cast<std::size_t>(MouseButton::Count);
    static constexpr std::size_t kGamepadButtonCount = static_cast<std::size_t>(GamepadButton::Count);
    static constexpr std::size_t kGamepadAxisCount = static_cast<std::size_t>(GamepadAxis::Count);

    std::array<bool, kKeyCount> m_keysDown{};
    std::array<bool, kKeyCount> m_keysPressed{};
    std::array<bool, kKeyCount> m_keysReleased{};
    std::array<bool, kKeyCount> m_keysRepeated{};
    std::array<bool, kButtonCount> m_buttonsDown{};
    std::array<bool, kButtonCount> m_buttonsPressed{};
    std::array<bool, kButtonCount> m_buttonsReleased{};
    Vec2 m_mousePosition{0.0f};
    Vec2 m_mouseDelta{0.0f};
    float m_wheelDelta = 0.0f;
    std::string m_text;
    bool m_gamepadConnected = false;
    GamepadStyle m_gamepadStyle = GamepadStyle::Xbox;
    std::array<bool, kGamepadButtonCount> m_gamepadDown{};
    std::array<bool, kGamepadButtonCount> m_gamepadPressed{};
    std::array<bool, kGamepadButtonCount> m_gamepadReleased{};
    std::array<float, kGamepadAxisCount> m_gamepadAxes{};
    // Забранное интерфейсом в этом кадре (InputFeeder::take...).
    std::array<bool, kKeyCount> m_keysTaken{};
    std::array<bool, kButtonCount> m_buttonsTaken{};
    std::array<bool, kGamepadButtonCount> m_gamepadTaken{};
    bool m_wheelTaken = false;
    bool m_textTaken = false;

    struct ActionState {
        bool down = false;
        bool pressed = false;
        bool released = false;
        float value = 0.0f;
        float rate = 0.0f;
        float delta = 0.0f;
        bool muted = false;
    };

    const ActionState* findAction(std::string_view action) const;

    std::map<std::string, ActionState, std::less<>> m_actions;
    // Группы, которые пускает стек контекстов; без контекстов - все.
    bool m_allGroupsActive = true;
    std::set<std::string, std::less<>> m_activeGroups;
};

// Насколько ось действия сдвигает величину за кадр: сдвиг мыши - perUnit
// за единицу, отклонение стика и клавиш - perSecond за секунду. Так обзор,
// приближение и движение от мыши и от стика не зависят от частоты кадров.
YQLORA_API float actionChange(
    const Input& input,
    std::string_view action,
    float perUnit,
    float perSecond,
    float deltaSeconds
);

} // namespace yqlora
