#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/math/Rect.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/ui/Control.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace yqlora::editor {

class EditorSession;

// Якоря и отступы RectTransform разом.
struct RectEdit {
    Vec2 anchorMin{0.0f};
    Vec2 anchorMax{0.0f};
    Vec2 offsetMin{0.0f};
    Vec2 offsetMax{0.0f};

    bool operator==(const RectEdit&) const = default;
};

// Ручки прямоугольника элемента в 2D-виде холста.
enum class UiHandle : std::uint8_t {
    Move,
    Left,
    Right,
    Top,
    Bottom,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
};

// Привязка при перетаскивании, в единицах холста: края - к сетке step (0 -
// без сетки) и к краям edges ближе distance.
struct UiSnapping {
    float step = 0.0f;
    float distance = 0.0f;
    std::span<const float> xEdges{};
    std::span<const float> yEdges{};
};

// Прямоугольник родителя в раскладке: предка-элемента или холста.
Rect parentRectOf(const Control& control);

// Нынешние якоря и отступы элемента.
RectEdit rectEditOf(const Control& control);

// Якоря и отступы, при которых элемент с якорями preset стоит в rect
// (единицы холста) в нынешнем прямоугольнике родителя.
RectEdit rectEditFor(const Control& control, AnchorPreset preset, const Rect& rect);

// То же с нынешними якорями элемента.
RectEdit rectEditKeepingAnchors(const Control& control, const Rect& rect);

// Ставит якоря и отступы прямо на элемент, без истории.
void applyRectEdit(Control& control, const RectEdit& edit);

// Прямоугольник после сдвига ручки handle на delta от start, с привязкой
// двигающихся краёв. Края не переходят друг через друга.
Rect draggedRect(const Rect& start, UiHandle handle, const Vec2& delta, const UiSnapping& snapping);

// Брошенная на 2D-вид текстура: новый Image ребёнком parent (холст или
// элемент), размером с картинку и серединой в at (единицы холста), одним
// шагом истории. nullptr, если ресурс не текстура.
Control* dropTexture(EditorSession& session, Node& parent, ResourceId texture, const Vec2& at);

// Брошенный на надпись шрифт: её шрифт, одним шагом истории. false, если
// ресурс не шрифт или ничего не изменилось.
bool dropFont(EditorSession& session, Node& label, ResourceId font);

// Готовые якоря preset, а видимый прямоугольник остаётся на месте: одним
// шагом истории. false, если ничего не изменилось.
bool setAnchorPresetKeepingRect(EditorSession& session, Control& control, AnchorPreset preset);

} // namespace yqlora::editor
