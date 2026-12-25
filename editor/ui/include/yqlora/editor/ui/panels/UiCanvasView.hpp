#pragma once

#include "yqlora/editor/ui/widgets/RenderView.hpp"

#include "yqlora/editor/CanvasViewport.hpp"
#include "yqlora/editor/ComponentSnapshot.hpp"
#include "yqlora/editor/UiEditing.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <imgui.h>

#include <memory>
#include <optional>

namespace yqlora {
class UiCanvas;
} // namespace yqlora

namespace yqlora::editor {

struct EditorContext;

// 2D-вид холста в окне сцены: интерфейс игрока размером экрана интерфейса
// (окна "Игра"), вписанный в окно, пока его не приблизили колесом (к
// курсору) и не сдвинули средней кнопкой (Home или кнопка в углу -
// вписать снова), рамки элементов, ручки и якоря
// выбранного. Щелчок выбирает элемент, тяга двигает его и меняет размер с
// привязкой к пикселям и краям соседей (один шаг истории на тягу), правая
// кнопка - готовые якоря, брошенная текстура - Image, шрифт на надпись - её
// шрифт.
class UiCanvasView {
public:
    // Рендерер пересоздают: текстура вида уходит вместе с ним.
    void release()
    {
        m_view.release();
    }

    void draw(EditorContext& context, UiCanvas& canvas, const ImVec2& origin, const ImVec2& size);

private:
    struct Placement;
    struct Drag {
        NodeId control = 0;
        UiHandle handle = UiHandle::Move;
        ImVec2 start{};
        Rect startRect{};
        std::unique_ptr<ComponentSnapshot> before;
    };

    void drawOverlay(EditorContext& context, UiCanvas& canvas, const Placement& placement);
    void handleMouse(EditorContext& context, UiCanvas& canvas, const Placement& placement, bool hovered);
    void drawAnchorMenu(EditorContext& context);
    void handleView(const Vec2& panel, const Vec2& screen, const Vec2& origin, bool hovered);
    void drawZoom(const Vec2& panel, const Vec2& screen, const ImVec2& origin);
    void acceptDrop(EditorContext& context, UiCanvas& canvas, const Placement& placement);

    RenderView m_view;
    CanvasViewport m_viewport;
    bool m_panning = false;
    std::optional<Drag> m_drag;
    // Элемент, для которого открыто меню якорей.
    NodeId m_menuControl = 0;
};

} // namespace yqlora::editor
