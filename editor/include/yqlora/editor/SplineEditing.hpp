#pragma once

#include "yqlora/math/Math.hpp"

#include <cstddef>

namespace yqlora {
class Node3D;
class Spline;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;
struct SnapSettings;

// Новый узел "Spline" со сплайном из трёх точек (прямо и поворот) там,
// куда смотрит окно сцены (по правилам dropPoint), одной правкой; узел
// выбирается.
Node3D* createSpline(EditorSession& session, const SnapSettings& snap);

// Точка сплайна на расстоянии distance вдоль кривой, не меняя её формы:
// отрезок делится точно, у новой точки и у концов отрезка касательные
// становятся своими (Free) с теми же значениями. Номер новой точки.
std::size_t insertPointOnCurve(Spline& spline, float distance);

// Касательная выхода точки index (оси узла): точка становится Free; вход
// повторяет выход (кривая проходит точку гладко), если не separate.
void setPointTangent(Spline& spline, std::size_t index, const Vec3& outTangent, bool separate = false);

} // namespace yqlora::editor
