#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainRegion.hpp"

#include <bit>
#include <span>
#include <vector>

namespace yqlora {

// Уровни детализации ландшафта (CDLOD, Strugar 2009). Дерево квадрантов над
// сеткой высот: лист - kTerrainNodeCells клеток на сторону, каждый уровень
// выше - вдвое больше. Рисуется всегда четверть узла (квадрант) одной сеткой
// kTerrainQuadrantGrid x kTerrainQuadrantGrid квадов, экземплярами: шаг
// сетки четверти узла уровня L - клетка, умноженная на 2^L. Узел в дальности
// своего уровня и вне дальности уровня ниже рисуется своими четвертями
// целиком; ближе - уходит к детям, а дети вне своей дальности рисуются
// четвертями родителя. Вершины у конца дальности уровня плавно сходятся к
// сетке уровня выше (шейдер), поэтому соседние уровни стыкуются без щелей.
inline constexpr int kTerrainNodeCells = 32;
inline constexpr int kTerrainQuadrantGrid = kTerrainNodeCells / 2;
// Доля дальности уровня, после которой его вершины начинают сходиться к
// сетке уровня выше (от дальности уровня ниже до своей).
inline constexpr float kTerrainMorphStart = 0.66f;
// Ближняя дальность не меньше стольких листов: иначе соседние четверти
// разошлись бы больше чем на уровень.
inline constexpr float kMinTerrainLodLeaves = 2.0f;
// Уровней не больше, чем у самой подробной сетки высот.
inline constexpr int kMaxTerrainLevels = std::countr_zero(
                                             static_cast<unsigned>(kMaxTerrainResolution / kTerrainNodeCells)
                                         )
                                         + 1;

// Наименьшая и наибольшая высота в метрах каждого узла каждого уровня: по
// ним коробки узлов для дальностей и пирамиды видимости. И ошибка формы:
// как далеко полная сетка высот отходит от сетки уровня; по ней грубый
// уровень не подходит к камере ближе, чем его ошибку видно. Строится
// один раз на ревизию ресурса, после правок из кода обновляется над их
// областью.
struct TerrainHeightTree {
    int levels = 0;
    // Метров на клетку сетки высот.
    float cellSize = 0.0f;
    // [уровень][z * nodesPerSide + x], уровень 0 - листья; x - min, y - max.
    std::vector<std::vector<Vec2>> ranges;
    // [уровень][z * nodesPerSide + x]: ошибка сетки уровня внутри узла -
    // наибольшее расстояние от точки полной сетки до сетки уровня, метры,
    // оценка сверху (у листьев 0). Ошибка узла - ошибка его детей плюс
    // наибольшее расстояние от сетки детей до его сетки: у стенки это сдвиг
    // вбок, а не метры по вертикали.
    std::vector<std::vector<float>> errors;
    // [уровень]: наибольшая ошибка уровня по всему ландшафту, метры.
    std::vector<float> levelErrors;

    int nodesPerSide(int level) const
    {
        return 1 << (levels - 1 - level);
    }

    float nodeSize(int level) const
    {
        return cellSize * static_cast<float>(kTerrainNodeCells << level);
    }
};

YQLORA_API TerrainHeightTree buildTerrainHeightTree(const TerrainData& data);
// Дерево заново над областью отсчётов сетки высот: листья с этими отсчётами и
// их предки.
YQLORA_API void updateTerrainHeightTree(TerrainHeightTree& tree, const TerrainData& data, const TerrainRegion& samples);

// Четверть узла для шейдера: угол в локальных x и z ландшафта, сторона в
// метрах и уровень (чьей сетки шаг и чьи дальности у схождения вершин).
// Входы экземпляра terrain.glsl.
struct TerrainInstance {
    Vec2 origin{0.0f};
    float size = 0.0f;
    float level = 0.0f;
};

// Камера уровней глазами ошибки формы: где она в осях ландшафта, её
// проекция и высота её цели в пикселях (0 - ошибка формы не учитывается,
// только дальности).
struct TerrainLodView {
    Vec3 camera{0.0f};
    Mat4 projection{1.0f};
    float screenHeight = 0.0f;
};

// Дальности уровней в метрах: ближняя - lodDistance (не меньше
// kMinTerrainLodLeaves листов), каждая следующая вдвое больше, у верхнего
// уровня - без предела. Дальность уровня L ещё и такая, что ни в одном узле
// уровня L + 1 его ошибка не видна больше чем на maxErrorPixels пикселей
// там, где вершины L уже сходятся к его сетке: узел, чью ошибку видно,
// остаётся ближе. Форма земли вдали та же, меньше только треугольников, а
// подробность держат только те места, где без неё видно разницу.
YQLORA_API std::vector<float> terrainLodRanges(
    const TerrainHeightTree& tree,
    float lodDistance,
    float maxErrorPixels,
    const TerrainLodView& view
);

// Где вершины уровня начинают и кончают сходиться: x - начало, y - конец,
// по уровням.
YQLORA_API std::vector<Vec2> terrainMorphRanges(std::span<const float> ranges);

// Четверти узлов, которые рисует вид: камера lodCamera в локальных осях
// ландшафта выбирает уровни, пирамида frustum (мир) отсекает невидимое,
// world - из локальных осей ландшафта в мир. Тени выбирают уровни по главной
// камере, а отсекают своей пирамидой.
YQLORA_API void selectTerrainInstances(
    const TerrainHeightTree& tree,
    std::span<const float> ranges,
    const Vec3& lodCamera,
    const Frustum& frustum,
    const Mat4& world,
    std::vector<TerrainInstance>& out
);

// Коробка всего ландшафта в локальных осях.
YQLORA_API Bounds terrainLocalBounds(const TerrainHeightTree& tree);

} // namespace yqlora
