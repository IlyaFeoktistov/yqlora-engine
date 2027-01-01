#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

#include "yqlora/math/Ray.hpp"

#include <imgui.h>

namespace yqlora {
class DebugLines;
class Node3D;
} // namespace yqlora

#include <optional>

namespace yqlora::editor {

// Толщина линий контуров (камеры, свет) в пикселях.
inline constexpr float kGizmoLineThickness = 1.5f;
// Ручка, которую тянут мышью (стороны коллайдера, точка скрепления): радиус
// кружка и как близко к ней должен быть курсор, чтобы её поймать, в пикселях.
inline constexpr float kHandleRadius = 5.0f;
inline constexpr float kHandlePickPixels = 9.0f;

// Курсор в пикселях от угла картинки сцены.
Vec2 mouseInView(const GizmoContext& context);
// Луч из камеры через курсор.
Ray mouseRay(const GizmoContext& context);
// Расстояние от курсора до точки экрана, в пикселях.
float mouseDistance(const ImVec2& screen);
// Ручка-кружок в точке экрана screen.
void drawHandle(ImDrawList& list, const ImVec2& screen, ImU32 color);

// Шаг сетки для ручек: при включённой сетке или с Ctrl - шаг перемещения
// из привязки, иначе 0 (без сетки).
float snapStep(const GizmoContext& context);

// Окно кисти (Ландшафт, Растительность), отметившее panelFrame, видно:
// отметка этого или прошлого кадра, ведь окно рисуется до окна сцены или
// после него.
bool brushPanelShown(int panelFrame);

// Масштаб мировой матрицы узла по его осям.
Vec3 worldScale(const Node3D& node);
// Мировая матрица узла без масштаба: для фигур в метрах, а не в масштабе
// узла (сферы источника звука, стрелка ветра).
Mat4 unscaledWorld(const Node3D& node);

// Точка мира на экране окна сцены. nullopt, если она за камерой: деление на
// почти ноль, такую точку не рисуют.
std::optional<ImVec2> worldToScreen(const GizmoContext& context, const Vec3& point);

// Отрезок мира, если оба конца перед камерой.
void drawWorldLine(ImDrawList& list, const GizmoContext& context, const Vec3& a, const Vec3& b, ImU32 color);

// Отрезки lines (оба набора, с тестом глубины и без), переведённые в мир
// матрицей transform, цветом color, умноженным на цвет пера отрезка (у
// пера по умолчанию белый - тот же color): фигуры гизмо строятся теми же
// построителями, что и отладочная отрисовка.
void drawDebugLines(
    ImDrawList& list,
    const GizmoContext& context,
    const DebugLines& lines,
    const Mat4& transform,
    ImU32 color
);

} // namespace yqlora::editor
