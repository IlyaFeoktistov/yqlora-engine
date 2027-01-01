#include "yqlora/terrain/TerrainLod.hpp"

#include "yqlora/math/Triangle.hpp"

#include <algorithm>
#include <bit>
#include <limits>

namespace yqlora {

namespace {

// Четвертей у узла и их стороны: 2 x 2.
constexpr int kQuadrantsPerSide = 2;

// Задача выбора: дерево, дальности, камера, пирамида и куда класть.
struct Selection {
    const TerrainHeightTree& tree;
    std::span<const float> ranges;
    Vec3 camera;
    const Frustum& frustum;
    const Mat4& world;
    std::vector<TerrainInstance>& out;
};

Bounds nodeBounds(const TerrainHeightTree& tree, int level, int x, int z)
{
    const float size = tree.nodeSize(level);
    const Vec2 heights = tree.ranges[static_cast<std::size_t>(level)]
                                    [static_cast<std::size_t>(z * tree.nodesPerSide(level) + x)];

    return {
        Vec3(static_cast<float>(x) * size, heights.x, static_cast<float>(z) * size),
        Vec3(static_cast<float>(x + 1) * size, heights.y, static_cast<float>(z + 1) * size),
    };
}

// Касается ли шар коробки.
bool reaches(const Vec3& centre, float radius, const Bounds& box)
{
    const Vec3 nearest = glm::clamp(centre, box.min, box.max);
    const Vec3 offset = centre - nearest;

    return glm::dot(offset, offset) <= radius * radius;
}

// Докуда от камеры узел (level, x, z) должен оставаться уровнем ниже,
// чтобы его ошибка нигде не занимала больше maxErrorPixels пикселей: 0 -
// ошибку не видно нигде в нём.
float shapeDistance(
    const TerrainHeightTree& tree,
    int level,
    int x,
    int z,
    float maxErrorPixels,
    const TerrainLodView& view
)
{
    const float error = tree.errors[static_cast<std::size_t>(level)]
                                   [static_cast<std::size_t>(z * tree.nodesPerSide(level) + x)];
    if (error <= 0.0f || view.screenHeight <= 0.0f) {
        return 0.0f;
    }
    const Bounds box = nodeBounds(tree, level, x, z);
    const Vec3 farthest = glm::max(glm::abs(view.camera - box.min), glm::abs(view.camera - box.max));
    const float farDistance = glm::length(farthest);
    // projection[1][1] - котангенс половины угла обзора по вертикали у
    // перспективы и 2 / высота у ортографической; projection[3][3] - 0 у
    // перспективы, 1 у ортографической.
    const float pixelsPerMetre = view.projection[1][1] * view.screenHeight * 0.5f;
    if (view.projection[3][3] != 0.0f) {
        return error * pixelsPerMetre > maxErrorPixels ? farDistance : 0.0f;
    }
    // У перспективы пиксели ошибки падают с расстоянием: дальше этого её
    // уже не видно.
    const float hidden = error * pixelsPerMetre / maxErrorPixels;
    const Vec3 nearest = glm::clamp(view.camera, box.min, box.max);
    if (glm::distance(view.camera, nearest) >= hidden) {
        return 0.0f;
    }

    return std::min(hidden, farDistance);
}

bool visible(const Selection& selection, const Bounds& box)
{
    return intersects(selection.frustum, transformBounds(box, selection.world));
}

// Четверть (qx, qz) узла уровня level, если она видна. Её коробка - коробка
// ребёнка (у листа - самого листа: детей нет, высоты те же).
void addQuadrant(const Selection& selection, int level, int x, int z, int qx, int qz)
{
    const TerrainHeightTree& tree = selection.tree;
    const Bounds box = level > 0 ? nodeBounds(tree, level - 1, x * kQuadrantsPerSide + qx, z * kQuadrantsPerSide + qz)
                                 : nodeBounds(tree, level, x, z);
    const float half = tree.nodeSize(level) / static_cast<float>(kQuadrantsPerSide);
    const Vec2 origin(
        static_cast<float>(x) * tree.nodeSize(level) + static_cast<float>(qx) * half,
        static_cast<float>(z) * tree.nodeSize(level) + static_cast<float>(qz) * half
    );
    Bounds quadrant = box;
    quadrant.min.x = origin.x;
    quadrant.min.z = origin.y;
    quadrant.max.x = origin.x + half;
    quadrant.max.z = origin.y + half;
    if (visible(selection, quadrant)) {
        selection.out.push_back({origin, half, static_cast<float>(level)});
    }
}

// false - узел вне своей дальности: его место рисует родитель.
bool selectNode(const Selection& selection, int level, int x, int z)
{
    const Bounds box = nodeBounds(selection.tree, level, x, z);
    const bool top = level == selection.tree.levels - 1;
    if (!top && !reaches(selection.camera, selection.ranges[static_cast<std::size_t>(level)], box)) {
        return false;
    }
    if (!visible(selection, box)) {
        return true;
    }
    if (level == 0 || !reaches(selection.camera, selection.ranges[static_cast<std::size_t>(level - 1)], box)) {
        for (int qz = 0; qz < kQuadrantsPerSide; ++qz) {
            for (int qx = 0; qx < kQuadrantsPerSide; ++qx) {
                addQuadrant(selection, level, x, z, qx, qz);
            }
        }

        return true;
    }
    for (int qz = 0; qz < kQuadrantsPerSide; ++qz) {
        for (int qx = 0; qx < kQuadrantsPerSide; ++qx) {
            if (!selectNode(selection, level - 1, x * kQuadrantsPerSide + qx, z * kQuadrantsPerSide + qz)) {
                addQuadrant(selection, level, x, z, qx, qz);
            }
        }
    }

    return true;
}

} // namespace

namespace {

// Наименьшая и наибольшая высота листа (x, z) с его краями: край общий с
// соседом.
Vec2 leafRange(const TerrainData& data, int x, int z)
{
    const int samples = terrainSamples(data.settings);
    std::uint16_t lowest = kMaxTerrainHeightValue;
    std::uint16_t highest = 0;
    for (int sz = z * kTerrainNodeCells; sz <= (z + 1) * kTerrainNodeCells; ++sz) {
        for (int sx = x * kTerrainNodeCells; sx <= (x + 1) * kTerrainNodeCells; ++sx) {
            const std::uint16_t value = data.heights[static_cast<std::size_t>(sz * samples + sx)];
            lowest = std::min(lowest, value);
            highest = std::max(highest, value);
        }
    }

    return {terrainHeight(data.settings, lowest), terrainHeight(data.settings, highest)};
}

// Отсчёт (sx, sz) сетки высот - точка в осях ландшафта, метры.
Vec3 samplePoint(const TerrainData& data, float cellSize, int sx, int sz)
{
    const int samples = terrainSamples(data.settings);
    const float height = terrainHeight(data.settings, data.heights[static_cast<std::size_t>(sz * samples + sx)]);

    return {static_cast<float>(sx) * cellSize, height, static_cast<float>(sz) * cellSize};
}

// Насколько вершины сетки уровня level - 1 внутри узла (x, z) уровня level
// далеки от сетки уровня level, метры. Треугольник мелкой сетки лежит
// в одном треугольнике крупной, расстояние до треугольника выпукло -
// поэтому дальше всего от крупной сетки вершины мелкой, а у вершины
// берётся треугольник крупной, что над ней (на ребре - каждый).
float stepError(const TerrainData& data, float cellSize, int level, int x, int z)
{
    const int cells = kTerrainNodeCells << level;
    const int coarse = 1 << level;
    const int fine = coarse >> 1;
    const int lastCell = data.settings.resolution / coarse - 1;
    float error = 0.0f;
    for (int sz = z * cells; sz <= (z + 1) * cells; sz += fine) {
        for (int sx = x * cells; sx <= (x + 1) * cells; sx += fine) {
            if (sx % coarse == 0 && sz % coarse == 0) {
                continue;
            }
            const Vec3 point = samplePoint(data, cellSize, sx, sz);
            // Клетки крупной сетки, чей квадрат с краями содержит отсчёт.
            for (int cz = std::max((sz - 1) / coarse, 0); cz <= std::min(sz / coarse, lastCell); ++cz) {
                for (int cx = std::max((sx - 1) / coarse, 0); cx <= std::min(sx / coarse, lastCell); ++cx) {
                    const int u = sx - cx * coarse;
                    const int w = sz - cz * coarse;
                    const int x0 = cx * coarse;
                    const int z0 = cz * coarse;
                    const Vec3 corner = samplePoint(data, cellSize, x0, z0);
                    const Vec3 diagonal = samplePoint(data, cellSize, x0 + coarse, z0 + coarse);
                    // Диагональ клетки из (x, z) в (x + 1, z + 1), как у сетки
                    // четверти: над ней треугольник с +X, под ней - с +Z.
                    if (u >= w) {
                        const Vec3 side = samplePoint(data, cellSize, x0 + coarse, z0);
                        error = std::max(
                            error,
                            glm::distance(point, closestPointOnTriangle(point, corner, side, diagonal))
                        );
                    }
                    if (w >= u) {
                        const Vec3 side = samplePoint(data, cellSize, x0, z0 + coarse);
                        error = std::max(
                            error,
                            glm::distance(point, closestPointOnTriangle(point, corner, side, diagonal))
                        );
                    }
                }
            }
        }
    }

    return error;
}

// Узлы уровня level с from по to (включительно, в узлах) - заново из детей.
void updateParents(TerrainHeightTree& tree, const TerrainData& data, int level, glm::ivec2 from, glm::ivec2 to)
{
    const int side = tree.nodesPerSide(level);
    const int childSide = tree.nodesPerSide(level - 1);
    const std::vector<Vec2>& children = tree.ranges[static_cast<std::size_t>(level - 1)];
    const std::vector<float>& childErrors = tree.errors[static_cast<std::size_t>(level - 1)];
    std::vector<Vec2>& nodes = tree.ranges[static_cast<std::size_t>(level)];
    std::vector<float>& errors = tree.errors[static_cast<std::size_t>(level)];
    for (int z = from.y; z <= to.y; ++z) {
        for (int x = from.x; x <= to.x; ++x) {
            Vec2 range(std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest());
            float error = 0.0f;
            for (int qz = 0; qz < kQuadrantsPerSide; ++qz) {
                for (int qx = 0; qx < kQuadrantsPerSide; ++qx) {
                    const auto child = static_cast<std::size_t>(
                        (z * kQuadrantsPerSide + qz) * childSide + x * kQuadrantsPerSide + qx
                    );
                    range = Vec2(std::min(range.x, children[child].x), std::max(range.y, children[child].y));
                    error = std::max(error, childErrors[child]);
                }
            }
            const auto node = static_cast<std::size_t>(z * side + x);
            nodes[node] = range;
            errors[node] = error + stepError(data, tree.cellSize, level, x, z);
        }
    }
}

} // namespace

TerrainHeightTree buildTerrainHeightTree(const TerrainData& data)
{
    const TerrainSettings& settings = data.settings;
    const int leaves = settings.resolution / kTerrainNodeCells;
    TerrainHeightTree tree;
    tree.levels = std::countr_zero(static_cast<unsigned>(leaves)) + 1;
    tree.cellSize = settings.size / static_cast<float>(settings.resolution);
    tree.ranges.resize(static_cast<std::size_t>(tree.levels));
    tree.errors.resize(static_cast<std::size_t>(tree.levels));
    tree.levelErrors.resize(static_cast<std::size_t>(tree.levels));
    for (int level = 0; level < tree.levels; ++level) {
        const auto nodes = static_cast<std::size_t>(tree.nodesPerSide(level) * tree.nodesPerSide(level));
        tree.ranges[static_cast<std::size_t>(level)].resize(nodes);
        tree.errors[static_cast<std::size_t>(level)].resize(nodes);
    }
    updateTerrainHeightTree(
        tree,
        data,
        {.x = 0, .z = 0, .width = terrainSamples(settings), .height = terrainSamples(settings)}
    );

    return tree;
}

void updateTerrainHeightTree(TerrainHeightTree& tree, const TerrainData& data, const TerrainRegion& samples)
{
    const int leaves = tree.nodesPerSide(0);
    // Отсчёт s лежит в листьях s / kTerrainNodeCells и (s - 1) / kTerrainNodeCells.
    const auto leafOf = [&](int sample) {
        return std::clamp(sample / kTerrainNodeCells, 0, leaves - 1);
    };
    glm::ivec2 from(leafOf(samples.x - 1), leafOf(samples.z - 1));
    glm::ivec2 to(leafOf(samples.x + samples.width - 1), leafOf(samples.z + samples.height - 1));
    std::vector<Vec2>& leafRanges = tree.ranges.front();
    for (int z = from.y; z <= to.y; ++z) {
        for (int x = from.x; x <= to.x; ++x) {
            leafRanges[static_cast<std::size_t>(z * leaves + x)] = leafRange(data, x, z);
        }
    }
    for (int level = 1; level < tree.levels; ++level) {
        from /= kQuadrantsPerSide;
        to /= kQuadrantsPerSide;
        updateParents(tree, data, level, from, to);
    }
    for (int level = 0; level < tree.levels; ++level) {
        const std::vector<float>& errors = tree.errors[static_cast<std::size_t>(level)];
        tree.levelErrors[static_cast<std::size_t>(level)] = std::ranges::max(errors);
    }
}

std::vector<float> terrainLodRanges(
    const TerrainHeightTree& tree,
    float lodDistance,
    float maxErrorPixels,
    const TerrainLodView& view
)
{
    std::vector<float> ranges(static_cast<std::size_t>(tree.levels));
    float range = std::max(lodDistance, tree.nodeSize(0) * kMinTerrainLodLeaves);
    for (int level = 0; level < tree.levels; ++level) {
        if (level + 1 < tree.levels && tree.levelErrors[static_cast<std::size_t>(level + 1)] > 0.0f) {
            const int side = tree.nodesPerSide(level + 1);
            for (int z = 0; z < side; ++z) {
                for (int x = 0; x < side; ++x) {
                    // Вершины уровня L сходятся к сетке L + 1 не ближе доли
                    // kTerrainMorphStart его дальности.
                    range = std::max(
                        range,
                        shapeDistance(tree, level + 1, x, z, maxErrorPixels, view) / kTerrainMorphStart
                    );
                }
            }
        }
        ranges[static_cast<std::size_t>(level)] = range;
        // Без предела - наибольшее число, не бесконечность: схождение
        // вычитает дальности друг из друга.
        range = std::min(range, std::numeric_limits<float>::max() / 2.0f) * 2.0f;
    }
    if (!ranges.empty()) {
        ranges.back() = std::numeric_limits<float>::max();
    }

    return ranges;
}

std::vector<Vec2> terrainMorphRanges(std::span<const float> ranges)
{
    std::vector<Vec2> morphs;
    float previous = 0.0f;
    // У верхнего уровня дальность без предела: его вершины не сходятся.
    for (const float range : ranges) {
        morphs.emplace_back(previous + (range - previous) * kTerrainMorphStart, range);
        previous = range;
    }

    return morphs;
}

void selectTerrainInstances(
    const TerrainHeightTree& tree,
    std::span<const float> ranges,
    const Vec3& lodCamera,
    const Frustum& frustum,
    const Mat4& world,
    std::vector<TerrainInstance>& out
)
{
    if (tree.levels == 0) {
        return;
    }
    const Selection selection{tree, ranges, lodCamera, frustum, world, out};
    selectNode(selection, tree.levels - 1, 0, 0);
}

Bounds terrainLocalBounds(const TerrainHeightTree& tree)
{
    if (tree.levels == 0) {
        return {};
    }

    return nodeBounds(tree, tree.levels - 1, 0, 0);
}

} // namespace yqlora
