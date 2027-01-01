#pragma once

#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/math/Math.hpp"

namespace yqlora {
struct ZoneShape;
} // namespace yqlora

namespace yqlora::editor {

// Линии гизмо форм в осях узла (рисуются с его мировой матрицей), теми же
// построителями, что и отладочная отрисовка.

// Доля яркости края перехода зоны: он бледнее самой формы.
inline constexpr float kZoneBlendEdgeAlpha = 0.4f;

// Зона (отзвук, фон, объём постобработки и тумана): её форма и край
// перехода снаружи на blendDistance, бледнее. scale - масштаб узла по осям:
// форма растягивается им, а край в метрах, поэтому в осях узла край
// делится на масштаб. У Global - ничего.
DebugLines zoneShapeLines(const ZoneShape& shape, const Vec3& scale);

// Коробка размера size с серединой в узле (пробы звука, сетка GI).
DebugLines boxLines(const Vec3& size);

// Коробка декали размера size и стрелка по её -Z: куда она проецирует.
DebugLines decalLines(const Vec3& size);

// Куда дует зона ветра, в осях узла без масштаба: стрелка по -Z длиной в
// скорость (м/с - метры), у radial - стрелки от центра по шести осям.
// Отрицательная скорость разворачивает стрелки.
DebugLines windArrowLines(float speed, bool radial);

} // namespace yqlora::editor
