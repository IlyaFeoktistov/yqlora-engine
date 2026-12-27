#pragma once

#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/math/Math.hpp"

namespace yqlora {

struct SpatialSound;

} // namespace yqlora

namespace yqlora::editor {

// Линии гизмо звука в осях узла (рисуются с его мировой матрицей), теми же
// построителями, что и отладочная отрисовка.

// Источник: сферы minDistance и maxDistance; конус, если он уже полной
// сферы, - окружности внутреннего и внешнего угла на расстоянии
// minDistance вдоль взгляда (-Z) и рёбра от узла к внешней.
DebugLines spatialSoundLines(const SpatialSound& sound);

} // namespace yqlora::editor
