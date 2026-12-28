#include "yqlora/editor/TerrainBrushes.hpp"

#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainSurface.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora::editor {

namespace {

// Сетка точек карты: точка i - в (i + offset) * step метров, side точек на
// сторону. Высоты и дыры - отсчёты (offset 0), веса - середины текселей
// (offset 0.5).
struct Grid {
    int side = 0;
    float step = 1.0f;
    float offset = 0.0f;

    Vec2 position(int x, int z) const
    {
        return (Vec2(static_cast<float>(x), static_cast<float>(z)) + offset) * step;
    }
};

Grid sampleGrid(const TerrainSettings& settings)
{
    return {.side = terrainSamples(settings), .step = settings.size / static_cast<float>(settings.resolution)};
}

Grid texelGrid(const TerrainSettings& settings)
{
    return {
        .side = settings.weightResolution,
        .step = settings.size / static_cast<float>(settings.weightResolution),
        .offset = 0.5f,
    };
}

// Точки сетки в квадрате вокруг круга кисти; nullopt - вне карты.
std::optional<TerrainRegion> regionUnder(const Grid& grid, const Vec2& center, float radius)
{
    const auto first = [&](float at) {
        return std::max(static_cast<int>(std::ceil((at - radius) / grid.step - grid.offset)), 0);
    };
    const auto last = [&](float at) {
        return std::min(static_cast<int>(std::floor((at + radius) / grid.step - grid.offset)), grid.side - 1);
    };
    const TerrainRegion region{
        .x = first(center.x),
        .z = first(center.y),
        .width = last(center.x) - first(center.x) + 1,
        .height = last(center.y) - first(center.y) + 1,
    };
    if (region.width <= 0 || region.height <= 0) {
        return std::nullopt;
    }

    return region;
}

// Для каждой точки области: её номер в значениях, (x, z) в карте и сила
// кисти в ней (уже со strength).
template <typename Each>
void forEachUnder(
    const Grid& grid,
    const TerrainRegion& region,
    const TerrainBrush& brush,
    const Vec2& center,
    Each&& each
)
{
    for (int row = 0; row < region.height; ++row) {
        for (int column = 0; column < region.width; ++column) {
            const int x = region.x + column;
            const int z = region.z + row;
            const float weight = terrainBrushWeight(brush, glm::length(grid.position(x, z) - center));
            each(static_cast<std::size_t>(row * region.width + column), x, z, weight * brush.strength);
        }
    }
}

} // namespace

float terrainBrushWeight(const TerrainBrush& brush, float distance)
{
    const float radius = std::max(brush.radius, kMinTerrainBrushRadius);
    if (distance >= radius) {
        return 0.0f;
    }
    const float inner = radius * (1.0f - std::clamp(brush.falloff, 0.0f, 1.0f));
    if (distance <= inner) {
        return 1.0f;
    }
    const float edge = (radius - distance) / (radius - inner);

    return edge * edge * (3.0f - 2.0f * edge);
}

std::optional<TerrainHeightEdit> sculptTerrain(
    const TerrainData& data,
    TerrainTool tool,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds,
    float target
)
{
    if (tool == TerrainTool::Paint || tool == TerrainTool::CutHoles || tool == TerrainTool::FillHoles) {
        return std::nullopt;
    }
    const TerrainSettings& settings = data.settings;
    const Grid grid = sampleGrid(settings);
    const std::optional<TerrainRegion> region = regionUnder(grid, center, brush.radius);
    if (!region) {
        return std::nullopt;
    }
    const auto height = [&](int x, int z) {
        x = std::clamp(x, 0, grid.side - 1);
        z = std::clamp(z, 0, grid.side - 1);

        return terrainHeight(settings, data.heights[static_cast<std::size_t>(z * grid.side + x)]);
    };
    TerrainHeightEdit edit{.region = *region, .heights = {}};
    edit.heights.resize(static_cast<std::size_t>(region->width * region->height));
    forEachUnder(grid, *region, brush, center, [&](std::size_t value, int x, int z, float force) {
        const float current = height(x, z);
        const float blend = std::min(force * kTerrainBlendRate * seconds, 1.0f);
        float next = current;
        switch (tool) {
        case TerrainTool::Raise: next = current + force * kTerrainRaiseRate * seconds; break;
        case TerrainTool::Lower: next = current - force * kTerrainRaiseRate * seconds; break;
        case TerrainTool::Smooth: {
            float sum = 0.0f;
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dx = -1; dx <= 1; ++dx) {
                    sum += height(x + dx, z + dz);
                }
            }
            next = glm::mix(current, sum / 9.0f, blend);
            break;
        }
        case TerrainTool::Flatten: next = glm::mix(current, target, blend); break;
        case TerrainTool::SetHeight: next = glm::mix(current, brush.height, blend); break;
        default: break;
        }
        edit.heights[value] = next;
    });

    return edit;
}

std::optional<TerrainWeightEdit> paintTerrain(
    const TerrainData& data,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds
)
{
    if (brush.layer < 0 || static_cast<std::size_t>(brush.layer) >= data.weights.size()) {
        return std::nullopt;
    }
    const Grid grid = texelGrid(data.settings);
    const std::optional<TerrainRegion> region = regionUnder(grid, center, brush.radius);
    if (!region) {
        return std::nullopt;
    }
    const std::vector<std::uint8_t>& layer = data.weights[static_cast<std::size_t>(brush.layer)];
    TerrainWeightEdit edit{.region = *region, .weights = {}};
    edit.weights.resize(static_cast<std::size_t>(region->width * region->height));
    forEachUnder(grid, *region, brush, center, [&](std::size_t value, int x, int z, float force) {
        const float current = static_cast<float>(layer[static_cast<std::size_t>(z * grid.side + x)])
                              / static_cast<float>(kFullTerrainWeight);
        edit.weights[value] = std::min(current + force * kTerrainPaintRate * seconds, 1.0f);
    });

    return edit;
}

std::optional<TerrainHoleEdit> holeTerrain(
    const TerrainData& data,
    const TerrainBrush& brush,
    const Vec2& center,
    bool cut
)
{
    const Grid grid = sampleGrid(data.settings);
    const std::optional<TerrainRegion> region = regionUnder(grid, center, brush.radius);
    if (!region) {
        return std::nullopt;
    }
    // Дыра - там, где кисть сильнее половины, без учёта strength: край дыры
    // - круг, а не размытое пятно.
    constexpr float kHoleEdge = 0.5f;
    TerrainHoleEdit edit{.region = *region, .holes = {}};
    edit.holes.resize(static_cast<std::size_t>(region->width * region->height));
    forEachUnder(grid, *region, brush, center, [&](std::size_t value, int x, int z, float /*force*/) {
        const bool inside = terrainBrushWeight(brush, glm::length(grid.position(x, z) - center)) > kHoleEdge;
        const bool hole = data.holes[static_cast<std::size_t>(z * grid.side + x)] == kTerrainHole;
        edit.holes[value] = (inside ? cut : hole) ? std::uint8_t{1} : std::uint8_t{0};
    });

    return edit;
}

} // namespace yqlora::editor
