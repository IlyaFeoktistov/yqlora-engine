#pragma once

// Только для кода движка, который включает Jolt (Jolt.h - раньше этого файла).

#include "yqlora/math/Math.hpp"
#include "yqlora/terrain/TerrainEditing.hpp"

#include <Jolt/Geometry/AABox.h>
#include <Jolt/Physics/Collision/PhysicsMaterial.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>

#include <span>

namespace yqlora {

struct TerrainData;

// Земля ландшафта для столкновений - HeightFieldShape Jolt в осях
// ландшафта под масштабом узла scale: отсчёты сетки высот - вершины (та же
// диагональ клеток, что у сетки рендера), дыра - "без столкновения", у
// клетки - материал слоя с наибольшим весом (layerMaterials по слоям,
// без слоёв - fallback). Диапазон высот формы - весь диапазон ландшафта,
// поэтому правки высот из кода в нём не обрезаются; nullptr - Jolt форму
// не принял (в логе).
JPH::Ref<JPH::HeightFieldShape> joltTerrainShape(
    const TerrainData& data,
    const Vec3& scale,
    std::span<const JPH::PhysicsMaterial* const> layerMaterials,
    const JPH::PhysicsMaterial* fallback
);

// Догоняет форму правкой edit данных data на месте: высоты и дыры - по
// блокам формы вокруг области, веса - материалы клеток над областью. Только
// между шагами; после неё тело формы - NotifyShapeChanged.
void updateJoltTerrainShape(JPH::HeightFieldShape& shape, const TerrainData& data, const TerrainEdit& edit);

// Коробка правки edit в осях формы (ландшафта под масштабом scale) по всей
// высоте ландшафта: по ней будят тела, лежащие на изменённой земле.
JPH::AABox terrainEditBox(const TerrainData& data, const Vec3& scale, const TerrainEdit& edit);

} // namespace yqlora
