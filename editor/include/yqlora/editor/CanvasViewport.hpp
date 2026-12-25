#pragma once

#include "yqlora/math/Math.hpp"

#include <optional>

namespace yqlora {
struct UiFrameData;
} // namespace yqlora

namespace yqlora::editor {

// Масштаб вида холста интерфейса: меньше - экран в точку, больше - пиксель
// экрана во всё окно.
inline constexpr float kMinCanvasZoom = 0.1f;
inline constexpr float kMaxCanvasZoom = 32.0f;
// Во сколько раз меняет масштаб одно деление колеса.
inline constexpr float kCanvasZoomStep = 1.2f;

// Где экран интерфейса в панели: угол (точки окна от угла панели) и точек
// окна на пиксель экрана.
struct CanvasPlacement {
    Vec2 offset{0.0f};
    float scale = 1.0f;

    bool operator==(const CanvasPlacement&) const = default;
};

// Вид холста в окне сцены без ImGui: вписан в панель, пока его не
// приблизили и не сдвинули; приближение - к точке под курсором, чтобы она
// оставалась на месте.
class CanvasViewport {
public:
    CanvasPlacement placement(const Vec2& panel, const Vec2& screen) const;

    // Масштаб меняется в factor раз вокруг point (точки от угла панели), в
    // пределах kMinCanvasZoom..kMaxCanvasZoom от вписанного.
    void zoomAt(const Vec2& point, float factor, const Vec2& panel, const Vec2& screen);
    void pan(const Vec2& delta, const Vec2& panel, const Vec2& screen);

    // Снова вписан: и после смены размера панели.
    void fit()
    {
        m_free.reset();
    }

    bool fitted() const
    {
        return !m_free;
    }

    // Масштаб от вписанного: 1 - вписан.
    float zoom(const Vec2& panel, const Vec2& screen) const;

private:
    std::optional<CanvasPlacement> m_free;
};

// Вписанный экран screen в панель panel, посередине.
CanvasPlacement fittedPlacement(const Vec2& panel, const Vec2& screen);

// Часть экрана интерфейса, видная в панели при placement: угол (от угла
// панели) и размер в точках окна. Размер 0 - экран весь за краем.
struct CanvasVisibleArea {
    Vec2 origin{0.0f};
    Vec2 size{0.0f};
};

CanvasVisibleArea visibleArea(const CanvasPlacement& placement, const Vec2& panel, const Vec2& screen);

// Переводит кадр интерфейса из пикселей экрана в точки видной части
// area при placement: вершины и обрезки сдвигаются и масштабируются, а
// screenSize становится размером видной части. Скругления, рамки и текст
// сглаживаются по пикселям цели, поэтому приближенный интерфейс остаётся
// резким, а не растянутой картинкой.
void placeUiFrame(UiFrameData& ui, const CanvasPlacement& placement, const CanvasVisibleArea& area);

} // namespace yqlora::editor
