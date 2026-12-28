#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/terrain/TerrainConstants.hpp"
#include "yqlora/terrain/TerrainRegion.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace yqlora {

struct TerrainData;

// Точка поверхности в осях ландшафта: высота в метрах и нормаль.
struct TerrainSurfacePoint {
    float height = 0.0f;
    Vec3 normal{0.0f, 1.0f, 0.0f};
};

// Поверхность в точке local (x и z осей ландшафта, метры от угла) - та же,
// что у столкновений и сетки рендера: клетка делится на два треугольника
// диагональю из отсчёта (x, z) в (x + 1, z + 1), высота - по плоскости
// треугольника, нормаль - его. Дыры не учитываются (высоты под ними
// хранятся); вне ландшафта - nullopt.
YQLORA_API std::optional<TerrainSurfacePoint> terrainSurfaceAt(const TerrainData& data, const Vec2& local);

// Первое пересечение луча origin + direction * t (оси ландшафта, direction
// единичный, t от 0 до maxDistance) с поверхностью, мимо дыр: t или nullopt.
// Шаг поиска - полклетки, затем уточнение делением пополам; гребень уже
// полуклетки луч может проскочить.
YQLORA_API std::optional<float> terrainRaycast(
    const TerrainData& data,
    const Vec3& origin,
    const Vec3& direction,
    float maxDistance
);

// В дыре ли точка: как у столкновений, у её треугольника есть отсчёт-дыра.
// Вне ландшафта - false.
YQLORA_API bool terrainHoleAt(const TerrainData& data, const Vec2& local);

// Веса слоёв в точке, 0..1, по порядку слоёв: между текселями - по прямой,
// как их смешивает шейдер. Вне ландшафта - пусто.
YQLORA_API std::vector<float> terrainLayerWeightsAt(const TerrainData& data, const Vec2& local);

// Слой с наибольшим весом в текселе карты весов под точкой: его
// физический материал у столкновений; kNoTerrainLayer - вне ландшафта или
// слоёв нет.
YQLORA_API int terrainLayerAt(const TerrainData& data, const Vec2& local);

// Слой с наибольшим весом в текселе под серединой каждой клетки сетки
// высот в области cells (в клетках): width * height номеров, строки вдоль
// +X. Для материалов клеток у столкновений; без слоёв - пусто.
YQLORA_API std::vector<std::uint8_t> terrainCellLayers(const TerrainData& data, const TerrainRegion& cells);

} // namespace yqlora
