#include "yqlora/terrain/TerrainSurface.hpp"

#include "yqlora/terrain/TerrainData.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

constexpr float kRayParallelEpsilon = 1e-8f;
// Делений пополам после шага, нашедшего землю: полклетки / 2^16.
constexpr int kRayRefineSteps = 16;

// Клетка сетки высот под точкой и доли внутри неё.
struct Cell {
    int x = 0;
    int z = 0;
    float fx = 0.0f;
    float fz = 0.0f;
    // Треугольник у отсчёта (x, z + 1), иначе - у (x + 1, z).
    bool lower = false;
};

std::optional<Cell> cellAt(const TerrainSettings& settings, const Vec2& local)
{
    const float cells = static_cast<float>(settings.resolution);
    const Vec2 grid = local / settings.size * cells;
    if (grid.x < 0.0f || grid.y < 0.0f || grid.x > cells || grid.y > cells) {
        return std::nullopt;
    }
    Cell cell;
    cell.x = std::min(static_cast<int>(grid.x), settings.resolution - 1);
    cell.z = std::min(static_cast<int>(grid.y), settings.resolution - 1);
    cell.fx = grid.x - static_cast<float>(cell.x);
    cell.fz = grid.y - static_cast<float>(cell.z);
    cell.lower = cell.fz >= cell.fx;

    return cell;
}

std::size_t sampleIndex(const TerrainSettings& settings, int x, int z)
{
    return static_cast<std::size_t>(z * terrainSamples(settings) + x);
}

// Тексель карты весов под точкой, прижатый к карте.
int weightTexel(const TerrainSettings& settings, float coordinate)
{
    const auto texel = static_cast<int>(
        std::floor(coordinate / settings.size * static_cast<float>(settings.weightResolution))
    );

    return std::clamp(texel, 0, settings.weightResolution - 1);
}

bool inside(const TerrainSettings& settings, const Vec2& local)
{
    return local.x >= 0.0f && local.y >= 0.0f && local.x <= settings.size && local.y <= settings.size;
}

int heaviestLayer(const TerrainData& data, std::size_t texel)
{
    int best = 0;
    for (std::size_t layer = 1; layer < data.weights.size(); ++layer) {
        if (data.weights[layer][texel] > data.weights[static_cast<std::size_t>(best)][texel]) {
            best = static_cast<int>(layer);
        }
    }

    return best;
}

} // namespace

std::optional<TerrainSurfacePoint> terrainSurfaceAt(const TerrainData& data, const Vec2& local)
{
    const TerrainSettings& settings = data.settings;
    const std::optional<Cell> cell = cellAt(settings, local);
    if (!cell) {
        return std::nullopt;
    }
    const auto height = [&](int x, int z) {
        return terrainHeight(settings, data.heights[sampleIndex(settings, x, z)]);
    };
    const float spacing = settings.size / static_cast<float>(settings.resolution);
    const float h00 = height(cell->x, cell->z);
    const float h11 = height(cell->x + 1, cell->z + 1);
    TerrainSurfacePoint point;
    if (cell->lower) {
        const float h01 = height(cell->x, cell->z + 1);
        point.height = h00 + cell->fz * (h01 - h00) + cell->fx * (h11 - h01);
        point.normal = glm::normalize(Vec3(h01 - h11, spacing, h00 - h01));
    } else {
        const float h10 = height(cell->x + 1, cell->z);
        point.height = h00 + cell->fz * (h11 - h10) + cell->fx * (h10 - h00);
        point.normal = glm::normalize(Vec3(h00 - h10, spacing, h10 - h11));
    }

    return point;
}

std::optional<float> terrainRaycast(
    const TerrainData& data,
    const Vec3& origin,
    const Vec3& direction,
    float maxDistance
)
{
    const TerrainSettings& settings = data.settings;
    // Отрезок луча внутри коробки ландшафта.
    const Vec3 low(0.0f, settings.minHeight, 0.0f);
    const Vec3 high(settings.size, settings.maxHeight, settings.size);
    float enter = 0.0f;
    float exit = maxDistance;
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(direction[axis]) < kRayParallelEpsilon) {
            if (origin[axis] < low[axis] || origin[axis] > high[axis]) {
                return std::nullopt;
            }
            continue;
        }
        float near = (low[axis] - origin[axis]) / direction[axis];
        float far = (high[axis] - origin[axis]) / direction[axis];
        if (near > far) {
            std::swap(near, far);
        }
        enter = std::max(enter, near);
        exit = std::min(exit, far);
    }
    if (enter > exit) {
        return std::nullopt;
    }
    // Над поверхностью (или в дыре) - false; вне карты - тоже.
    const auto below = [&](float t) {
        const Vec3 point = origin + direction * t;
        const Vec2 local(point.x, point.z);
        const std::optional<TerrainSurfacePoint> surface = terrainSurfaceAt(data, local);

        return surface && point.y <= surface->height && !terrainHoleAt(data, local);
    };
    const float step = 0.5f * settings.size / static_cast<float>(settings.resolution);
    float previous = enter;
    if (below(previous)) {
        return previous;
    }
    for (float t = enter + step; previous < exit; t += step) {
        const float current = std::min(t, exit);
        if (below(current)) {
            float outside = previous;
            float inside = current;
            for (int i = 0; i < kRayRefineSteps; ++i) {
                const float middle = 0.5f * (outside + inside);
                (below(middle) ? inside : outside) = middle;
            }

            return inside;
        }
        previous = current;
    }

    return std::nullopt;
}

bool terrainHoleAt(const TerrainData& data, const Vec2& local)
{
    const TerrainSettings& settings = data.settings;
    const std::optional<Cell> cell = cellAt(settings, local);
    if (!cell) {
        return false;
    }
    const auto hole = [&](int x, int z) {
        return data.holes[sampleIndex(settings, x, z)] == kTerrainHole;
    };
    const bool third = cell->lower ? hole(cell->x, cell->z + 1) : hole(cell->x + 1, cell->z);

    return hole(cell->x, cell->z) || hole(cell->x + 1, cell->z + 1) || third;
}

std::vector<float> terrainLayerWeightsAt(const TerrainData& data, const Vec2& local)
{
    const TerrainSettings& settings = data.settings;
    if (!inside(settings, local) || data.weights.empty()) {
        return {};
    }
    // Середина текселя i - в (i + 0.5) / weightResolution стороны.
    const int texels = settings.weightResolution;
    const float last = static_cast<float>(texels - 1);
    const Vec2 coordinate = glm::clamp(
        local / settings.size * static_cast<float>(texels) - 0.5f,
        Vec2(0.0f),
        Vec2(last)
    );
    const int x0 = static_cast<int>(coordinate.x);
    const int z0 = static_cast<int>(coordinate.y);
    const int x1 = std::min(x0 + 1, texels - 1);
    const int z1 = std::min(z0 + 1, texels - 1);
    const Vec2 fraction = coordinate - Vec2(static_cast<float>(x0), static_cast<float>(z0));
    std::vector<float> weights;
    for (const std::vector<std::uint8_t>& map : data.weights) {
        const auto at = [&](int x, int z) {
            return static_cast<float>(map[static_cast<std::size_t>(z * texels + x)]);
        };
        const float top = glm::mix(at(x0, z0), at(x1, z0), fraction.x);
        const float bottom = glm::mix(at(x0, z1), at(x1, z1), fraction.x);
        weights.push_back(glm::mix(top, bottom, fraction.y) / static_cast<float>(kFullTerrainWeight));
    }

    return weights;
}

int terrainLayerAt(const TerrainData& data, const Vec2& local)
{
    const TerrainSettings& settings = data.settings;
    if (!inside(settings, local) || data.weights.empty()) {
        return kNoTerrainLayer;
    }
    const int x = weightTexel(settings, local.x);
    const int z = weightTexel(settings, local.y);

    return heaviestLayer(data, static_cast<std::size_t>(z * settings.weightResolution + x));
}

std::vector<std::uint8_t> terrainCellLayers(const TerrainData& data, const TerrainRegion& cells)
{
    const TerrainSettings& settings = data.settings;
    if (data.weights.empty()) {
        return {};
    }
    const float spacing = settings.size / static_cast<float>(settings.resolution);
    const auto texelOf = [&](int cell) {
        return weightTexel(settings, (static_cast<float>(cell) + 0.5f) * spacing);
    };
    std::vector<int> columns(static_cast<std::size_t>(cells.width));
    for (int column = 0; column < cells.width; ++column) {
        columns[static_cast<std::size_t>(column)] = texelOf(cells.x + column);
    }
    std::vector<std::uint8_t> layers(static_cast<std::size_t>(cells.width * cells.height));
    for (int row = 0; row < cells.height; ++row) {
        const int texelRow = texelOf(cells.z + row) * settings.weightResolution;
        for (int column = 0; column < cells.width; ++column) {
            const auto texel = static_cast<std::size_t>(texelRow + columns[static_cast<std::size_t>(column)]);
            layers[static_cast<std::size_t>(row * cells.width + column)] = static_cast<std::uint8_t>(
                heaviestLayer(data, texel)
            );
        }
    }

    return layers;
}

} // namespace yqlora
