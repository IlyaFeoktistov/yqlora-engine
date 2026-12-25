#pragma once

#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/math/Math.hpp"

namespace yqlora {

struct SpatialSound;
struct ZoneShape;

} // namespace yqlora

namespace yqlora::editor {

// Линии гизмо звука в осях узла (рисуются с его мировой матрицей), теми же
// построителями, что и отладочная отрисовка.

// Источник: сферы minDistance и maxDistance; конус, если он уже полной
// сферы, - окружности внутреннего и внешнего угла на расстоянии
// minDistance вдоль взгляда (-Z) и рёбра от узла к внешней.
DebugLines spatialSoundLines(const SpatialSound& sound);

// Зона (отзвук, фон): её форма и край перехода снаружи на blendDistance.
// scale - масштаб узла по осям: форма растягивается им, а край в метрах,
// поэтому в осях узла край делится на масштаб. У Global - ничего.
DebugLines zoneShapeLines(const ZoneShape& shape, const Vec3& scale);

// Коробка проб звука размера size.
DebugLines probeBoxLines(const Vec3& size);

} // namespace yqlora::editor
