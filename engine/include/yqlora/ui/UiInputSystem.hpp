#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/input/Key.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/SceneSystem.hpp"
#include "yqlora/ui/Control.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace yqlora {

class InputFeeder;
class InputSettings;
class UiScreens;

// Ввод интерфейса игрока: указатель, фокус, клавиши и текст. Владелец
// сцены зовёт handleInput в начале кадра, до шагов сцены: элементы
// получают щелчки и действия интерфейса раньше скриптов, а то, что они
// забрали, скрипты и действия игры уже не видят (Input::consumedByUi).
//
// Указатель получает холст с наибольшим order, в нём - верхний элемент
// под указателем, что его не пропускает (PointerFilter). Пока фокуса нет,
// клавиатура и геймпад принадлежат игре; с фокусом действия UiUp ...
// UiCancel идут элементу в фокусе, а направления, которые он не взял,
// переводят фокус к соседу.
class YQLORA_API UiInputSystem final : public SceneSystem {
public:
    YQLORA_TYPE(UiInputSystem, SceneSystem)

    using SceneSystem::SceneSystem;

    // Элемент в фокусе; nullptr - фокуса нет.
    Control* focused() const;

    // Ставит фокус на control (nullptr - снимает). Элемент, который фокус не
    // принимает, его не получает.
    void setFocus(Control* control);

    Control* hovered() const;

    // Где указатель на экране игры (пиксели) в последнем кадре ввода; nullopt
    // - курсор захвачен (обзор мышью) или вне окна игры.
    std::optional<Vec2> pointer() const
    {
        return m_pointer;
    }

    // Верхний элемент, который принимает указатель в точке экрана (пиксели);
    // nullptr - там игра.
    Control* controlAt(const Vec2& screen) const;

    // Куда перейдёт фокус от from в направлении direction: сосед, заданный
    // вручную, иначе ближайший принимающий фокус элемент в ту сторону на
    // экране: в пределах 45 градусов или напротив, по расстоянию вдоль
    // направления и вдвое дороже - поперёк.
    Control* neighbour(const Control& from, FocusDirection direction) const;

    // control держит всплывающее окно (раскрытый список): нажатия указателя
    // сначала идут ему (Control::onPopupPointerDown). Одно окно на сцену:
    // новое закрывает прежнее.
    void openPopup(Control& control);
    void closePopup();

    Control* popup() const
    {
        return resolve(m_popup);
    }

    // Элемент в фокусе принимает текст: окно должно включить ввод текста.
    bool wantsTextInput() const;

    // pointer - положение указателя в пикселях экрана интерфейса
    // (UiSystem::screenSize), nullopt - указатель вне игры. Забирает у input
    // то, что взяли элементы, и пересчитывает действия по settings.
    void handleInput(InputFeeder& input, const InputSettings& settings, std::optional<Vec2> pointer);

private:
    std::optional<Vec2> m_pointer;
    // Элемент по ID, если он ещё в сцене, активен и на холсте.
    Control* resolve(NodeId id) const;
    void setHovered(Control* control);
    void handlePointer(InputFeeder& input, const Vec2& pointer);
    // Указатель всплывающему окну; true - окно было и забрало его.
    bool handlePopup(InputFeeder& input, const Vec2& pointer);
    void releaseCapture(InputFeeder& input, std::optional<Vec2> pointer);
    void handleFocusInput(InputFeeder& input, const InputSettings& settings);
    void takeAction(InputFeeder& input, const InputSettings& settings, std::string_view action);
    // UiCancel, который никто не взял, закрывает верхний экран меню.
    void closeOnCancel(InputFeeder& input, const InputSettings& settings);
    // Стек экранов верхнего холста, где есть открытые экраны.
    UiScreens* topScreens() const;
    // Верхний открытый модальный экран.
    const Node* modalScreen() const;

    static constexpr std::size_t kButtonCount = static_cast<std::size_t>(MouseButton::Count);

    NodeId m_hovered = 0;
    NodeId m_popup = 0;
    NodeId m_focused = 0;
    // Элемент, который забрал нажатую кнопку мыши, и эта кнопка.
    NodeId m_captured = 0;
    MouseButton m_captureButton = MouseButton::Left;
    // Кнопки, нажатые над интерфейсом без элемента, который их взял: до
    // отпускания они не доходят и до игры.
    std::array<bool, kButtonCount> m_blocked{};
};

// Элементы под точкой экрана screen сверху вниз, без тех, что пропускают
// указатель, до первого, что его останавливает (PointerFilter::Stop).
YQLORA_API std::vector<Control*> controlsAt(const UiSystem& system, const Vec2& screen);

// Пиксели экрана от элемента control в его единицы холста (как rect()),
// с поворотом и масштабом его и предков.
YQLORA_API Vec2 screenToControl(const Control& control, const Vec2& screen);

// Из единиц элемента в пиксели экрана: масштаб холста и повороты с
// масштабами элемента и его предков вокруг их точек опоры.
YQLORA_API Mat3 controlToScreen(const Control& control);

} // namespace yqlora
