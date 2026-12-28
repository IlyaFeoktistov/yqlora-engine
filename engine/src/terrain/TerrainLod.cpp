#include "yqlora/terrain/TerrainLod.hpp"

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

TerrainHeightTree buildTerrainHeightTree(const TerrainData& data)
{
    const TerrainSettings& settings = data.settings;
    const int leaves = settings.resolution / kTerrainNodeCells;
    const int samples = terrainSamples(settings);
    TerrainHeightTree tree;
    tree.levels = std::countr_zero(static_cast<unsigned>(leaves)) + 1;
    tree.cellSize = settings.size / static_cast<float>(settings.resolution);
    tree.ranges.resize(static_cast<std::size_t>(tree.levels));
    std::vector<Vec2>& leafRanges = tree.ranges.front();
    leafRanges.resize(static_cast<std::size_t>(leaves * leaves));
    for (int z = 0; z < leaves; ++z) {
        for (int x = 0; x < leaves; ++x) {
            std::uint16_t lowest = kMaxTerrainHeightValue;
            std::uint16_t highest = 0;
            // Отсчёты листа вместе с его краями: край общий с соседом.
            for (int sz = z * kTerrainNodeCells; sz <= (z + 1) * kTerrainNodeCells; ++sz) {
                for (int sx = x * kTerrainNodeCells; sx <= (x + 1) * kTerrainNodeCells; ++sx) {
                    const std::uint16_t value = data.heights[static_cast<std::size_t>(sz * samples + sx)];
                    lowest = std::min(lowest, value);
                    highest = std::max(highest, value);
                }
            }
            leafRanges[static_cast<std::size_t>(z * leaves + x)] = {
                terrainHeight(settings, lowest),
                terrainHeight(settings, highest),
            };
        }
    }
    for (int level = 1; level < tree.levels; ++level) {
        const int side = tree.nodesPerSide(level);
        const int childSide = tree.nodesPerSide(level - 1);
        const std::vector<Vec2>& children = tree.ranges[static_cast<std::size_t>(level - 1)];
        std::vector<Vec2>& nodes = tree.ranges[static_cast<std::size_t>(level)];
        nodes.assign(
            static_cast<std::size_t>(side * side),
            Vec2(std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest())
        );
        for (int z = 0; z < childSide; ++z) {
            for (int x = 0; x < childSide; ++x) {
                const Vec2 child = children[static_cast<std::size_t>(z * childSide + x)];
                Vec2& node = nodes[static_cast<std::size_t>(z / kQuadrantsPerSide * side + x / kQuadrantsPerSide)];
                node = Vec2(std::min(node.x, child.x), std::max(node.y, child.y));
            }
        }
    }

    return tree;
}

std::vector<float> terrainLodRanges(const TerrainHeightTree& tree, float lodDistance)
{
    std::vector<float> ranges(static_cast<std::size_t>(tree.levels));
    float range = std::max(lodDistance, tree.nodeSize(0) * kMinTerrainLodLeaves);
    for (float& each : ranges) {
        each = range;
        range *= 2.0f;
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
