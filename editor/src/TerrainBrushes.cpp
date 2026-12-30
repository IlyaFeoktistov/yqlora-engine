#include "yqlora/editor/TerrainBrushes.hpp"

#include "yqlora/editor/TerrainErosion.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainSurface.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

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

Grid detailGrid(const TerrainSettings& settings)
{
    return {
        .side = settings.detailResolution,
        .step = settings.size / static_cast<float>(settings.detailResolution),
        .offset = 0.5f,
    };
}

// Ступень террас ровная не вся: иначе подъёма между ступенями нет.
constexpr float kMaxTerraceFlat = 0.95f;
constexpr int kRgbaChannels = 4;
constexpr float kFullByte = 255.0f;

// Как далеко от середины достаёт кисть: повёрнутый квадрат штампа - на
// полудиагональ.
float brushReach(const TerrainBrush& brush)
{
    return brush.stamp ? brush.radius * glm::root_two<float>() : brush.radius;
}

// Маска штампа по прямой между текселями; uv вне 0..1 - ноль.
float stampAt(const TerrainStamp& stamp, const Vec2& uv)
{
    if (uv.x < 0.0f || uv.y < 0.0f || uv.x > 1.0f || uv.y > 1.0f) {
        return 0.0f;
    }
    const float gx = std::clamp(
        uv.x * static_cast<float>(stamp.width) - 0.5f,
        0.0f,
        static_cast<float>(stamp.width - 1)
    );
    const float gz = std::clamp(
        uv.y * static_cast<float>(stamp.height) - 0.5f,
        0.0f,
        static_cast<float>(stamp.height - 1)
    );
    const int x0 = static_cast<int>(gx);
    const int z0 = static_cast<int>(gz);
    const int x1 = std::min(x0 + 1, stamp.width - 1);
    const int z1 = std::min(z0 + 1, stamp.height - 1);
    const auto at = [&](int x, int z) {
        return stamp.mask[static_cast<std::size_t>(z * stamp.width + x)];
    };
    const float fx = gx - static_cast<float>(x0);
    const float fz = gz - static_cast<float>(z0);

    return glm::mix(glm::mix(at(x0, z0), at(x1, z0), fx), glm::mix(at(x0, z1), at(x1, z1), fx), fz);
}

// Пускает ли правило значение value в [low, high]: внутри 1, за границей
// гаснет до нуля за fade.
float ruleBand(float value, float low, float high, float fade)
{
    const float below = std::clamp(1.0f - (low - value) / fade, 0.0f, 1.0f);
    const float above = std::clamp(1.0f - (value - high) / fade, 0.0f, 1.0f);

    return std::min(below, above);
}

// Доля, которую правила пускают в точку position (оси ландшафта): слой
// avoidLayer - по текселю карты весов под ней.
float ruleFactor(const TerrainData& data, const TerrainPaintRule& rule, const Vec2& position)
{
    float factor = 1.0f;
    if (rule.bySlope || rule.byHeight) {
        if (const std::optional<TerrainSurfacePoint> surface = terrainSurfaceAt(data, position)) {
            if (rule.bySlope) {
                const float slope = glm::degrees(std::acos(std::clamp(surface->normal.y, -1.0f, 1.0f)));
                factor *= ruleBand(slope, rule.minSlope, rule.maxSlope, kRuleSlopeFade);
            }
            if (rule.byHeight) {
                factor *= ruleBand(surface->height, rule.minHeight, rule.maxHeight, kRuleHeightFade);
            }
        }
    }
    if (rule.avoidLayer >= 0 && static_cast<std::size_t>(rule.avoidLayer) < data.weights.size()) {
        const Grid weights = texelGrid(data.settings);
        const auto texelOf = [&](float at) {
            return std::clamp(static_cast<int>(std::floor(at / weights.step)), 0, weights.side - 1);
        };
        const auto texel = static_cast<std::size_t>(texelOf(position.y) * weights.side + texelOf(position.x));
        factor *= 1.0f
                  - static_cast<float>(data.weights[static_cast<std::size_t>(rule.avoidLayer)][texel])
                        / static_cast<float>(kFullTerrainWeight);
    }

    return factor;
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
            const float weight = terrainBrushWeight(brush, grid.position(x, z) - center);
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

float terrainBrushWeight(const TerrainBrush& brush, const Vec2& offset)
{
    const TerrainStamp* stamp = brush.stamp.get();
    if (!stamp || stamp->width <= 0 || stamp->height <= 0) {
        return terrainBrushWeight(brush, glm::length(offset));
    }
    const float angle = glm::radians(brush.stampRotation);
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    // Поворот точки назад - в оси штампа.
    const Vec2 local(offset.x * c + offset.y * s, -offset.x * s + offset.y * c);
    const float side = 2.0f * std::max(brush.radius, kMinTerrainBrushRadius);

    return stampAt(*stamp, local / side + 0.5f);
}

std::shared_ptr<const TerrainStamp> makeTerrainStamp(int width, int height, const std::vector<std::uint8_t>& rgba)
{
    if (width <= 0 || height <= 0 || rgba.size() < static_cast<std::size_t>(width * height * kRgbaChannels)) {
        return nullptr;
    }
    auto stamp = std::make_shared<TerrainStamp>();
    stamp->width = width;
    stamp->height = height;
    stamp->mask.resize(static_cast<std::size_t>(width * height));
    for (int z = 0; z < height; ++z) {
        const int row = height - 1 - z;
        for (int x = 0; x < width; ++x) {
            stamp->mask[static_cast<std::size_t>(
                z * width + x
            )] = static_cast<float>(rgba[static_cast<std::size_t>((row * width + x) * kRgbaChannels)]) / kFullByte;
        }
    }

    return stamp;
}

float TerrainHeightField::at(int x, int z) const
{
    x = std::clamp(x, 0, side - 1);
    z = std::clamp(z, 0, side - 1);

    return heights[static_cast<std::size_t>(z * side + x)];
}

TerrainHeightField terrainHeightField(const TerrainData& data)
{
    const TerrainSettings& settings = data.settings;
    TerrainHeightField field{
        .side = terrainSamples(settings),
        .step = settings.size / static_cast<float>(settings.resolution),
        .minHeight = settings.minHeight,
        .maxHeight = settings.maxHeight,
        .heights = {},
    };
    field.heights.reserve(data.heights.size());
    for (const std::uint16_t value : data.heights) {
        field.heights.push_back(terrainHeight(settings, value));
    }

    return field;
}

void applyTerrainHeightEdit(TerrainHeightField& field, const TerrainHeightEdit& edit)
{
    const TerrainRegion& region = edit.region;
    for (int row = 0; row < region.height; ++row) {
        for (int column = 0; column < region.width; ++column) {
            field.heights[static_cast<std::size_t>(
                (region.z + row) * field.side + region.x + column
            )] = edit.heights[static_cast<std::size_t>(row * region.width + column)];
        }
    }
}

float terraceHeight(float height, float step, float flat)
{
    if (step <= 0.0f) {
        return height;
    }
    const float base = std::floor(height / step) * step;
    const float share = (height - base) / step;

    return base + step * glm::smoothstep(std::clamp(flat, 0.0f, kMaxTerraceFlat), 1.0f, share);
}

std::optional<TerrainHeightEdit> sculptTerrain(
    const TerrainHeightField& field,
    TerrainTool tool,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds,
    float target,
    std::uint32_t seed
)
{
    if (tool == TerrainTool::Paint || tool == TerrainTool::CutHoles || tool == TerrainTool::FillHoles) {
        return std::nullopt;
    }
    const Grid grid{.side = field.side, .step = field.step};
    const std::optional<TerrainRegion> region = regionUnder(grid, center, brushReach(brush));
    if (!region) {
        return std::nullopt;
    }
    TerrainHeightEdit edit{.region = *region, .heights = {}};
    const auto count = static_cast<std::size_t>(region->width * region->height);
    edit.heights.resize(count);
    if (tool == TerrainTool::ThermalErosion || tool == TerrainTool::HydraulicErosion) {
        ErosionGrid erosion{.width = region->width, .height = region->height, .step = field.step};
        erosion.heights.resize(count);
        erosion.force.resize(count);
        forEachUnder(grid, *region, brush, center, [&](std::size_t value, int x, int z, float force) {
            erosion.heights[value] = field.at(x, z);
            erosion.force[value] = force;
        });
        if (tool == TerrainTool::ThermalErosion) {
            erodeThermal(erosion, brush.reposeAngle, seconds);
        } else {
            erodeHydraulic(erosion, seconds, seed);
        }
        for (std::size_t value = 0; value < count; ++value) {
            edit.heights[value] = std::clamp(erosion.heights[value], field.minHeight, field.maxHeight);
        }

        return edit;
    }
    forEachUnder(grid, *region, brush, center, [&](std::size_t value, int x, int z, float force) {
        const float current = field.at(x, z);
        const float blend = std::min(force * kTerrainBlendRate * seconds, 1.0f);
        float next = current;
        switch (tool) {
        case TerrainTool::Raise: next = current + force * kTerrainRaiseRate * seconds; break;
        case TerrainTool::Lower: next = current - force * kTerrainRaiseRate * seconds; break;
        case TerrainTool::Noise:
            if (brush.noise) {
                const Vec2 local = grid.position(x, z);
                const Vec4 world = brush.toWorld * Vec4(local.x, 0.0f, local.y, 1.0f);
                next = current + force * brush.noise->sample(world.x, world.z) * kTerrainRaiseRate * seconds;
            }
            break;
        case TerrainTool::Smooth: {
            float sum = 0.0f;
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dx = -1; dx <= 1; ++dx) {
                    sum += field.at(x + dx, z + dz);
                }
            }
            next = glm::mix(current, sum / 9.0f, blend);
            break;
        }
        case TerrainTool::Flatten: next = glm::mix(current, target, blend); break;
        case TerrainTool::SetHeight: next = glm::mix(current, brush.height, blend); break;
        case TerrainTool::Terrace:
            next = glm::mix(current, terraceHeight(current, brush.terraceStep, brush.terraceFlat), blend);
            break;
        default: break;
        }
        edit.heights[value] = std::clamp(next, field.minHeight, field.maxHeight);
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
    const std::optional<TerrainRegion> region = regionUnder(grid, center, brushReach(brush));
    if (!region) {
        return std::nullopt;
    }
    const std::vector<std::uint8_t>& layer = data.weights[static_cast<std::size_t>(brush.layer)];
    TerrainWeightEdit edit{.region = *region, .weights = {}};
    edit.weights.resize(static_cast<std::size_t>(region->width * region->height));
    forEachUnder(grid, *region, brush, center, [&](std::size_t value, int x, int z, float force) {
        const auto texel = static_cast<std::size_t>(z * grid.side + x);
        const float current = static_cast<float>(layer[texel]) / static_cast<float>(kFullTerrainWeight);
        const float allowed = force > 0.0f ? ruleFactor(data, brush.rule, grid.position(x, z)) : 0.0f;
        edit.weights[value] = std::min(current + force * allowed * kTerrainPaintRate * seconds, 1.0f);
    });

    return edit;
}

std::optional<TerrainDensityEdit> paintTerrainDetails(
    const TerrainData& data,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds,
    bool erase
)
{
    if (brush.detail < 0 || static_cast<std::size_t>(brush.detail) >= data.densities.size()) {
        return std::nullopt;
    }
    const Grid grid = detailGrid(data.settings);
    const std::optional<TerrainRegion> region = regionUnder(grid, center, brushReach(brush));
    if (!region) {
        return std::nullopt;
    }
    const std::vector<std::uint8_t>& density = data.densities[static_cast<std::size_t>(brush.detail)];
    TerrainDensityEdit edit{.region = *region, .densities = {}};
    edit.densities.resize(static_cast<std::size_t>(region->width * region->height));
    forEachUnder(grid, *region, brush, center, [&](std::size_t value, int x, int z, float force) {
        const float current = static_cast<float>(density[static_cast<std::size_t>(z * grid.side + x)])
                              / static_cast<float>(kFullTerrainDensity);
        const float step = force * kTerrainPaintRate * seconds;
        if (erase) {
            edit.densities[value] = std::max(current - step, 0.0f);
        } else {
            const float allowed = force > 0.0f ? ruleFactor(data, brush.rule, grid.position(x, z)) : 0.0f;
            edit.densities[value] = std::min(current + step * allowed, 1.0f);
        }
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
    const std::optional<TerrainRegion> region = regionUnder(grid, center, brushReach(brush));
    if (!region) {
        return std::nullopt;
    }
    // Дыра - там, где кисть сильнее половины, без учёта strength: край дыры
    // - круг или край маски штампа, а не размытое пятно.
    constexpr float kHoleEdge = 0.5f;
    TerrainHoleEdit edit{.region = *region, .holes = {}};
    edit.holes.resize(static_cast<std::size_t>(region->width * region->height));
    forEachUnder(grid, *region, brush, center, [&](std::size_t value, int x, int z, float /*force*/) {
        const bool inside = terrainBrushWeight(brush, grid.position(x, z) - center) > kHoleEdge;
        const bool hole = data.holes[static_cast<std::size_t>(z * grid.side + x)] == kTerrainHole;
        edit.holes[value] = (inside ? cut : hole) ? std::uint8_t{1} : std::uint8_t{0};
    });

    return edit;
}

std::optional<TerrainHoleEdit> meshHoleTerrain(
    const TerrainData& data,
    std::span<const Vec3> triangles,
    float margin,
    bool cut
)
{
    constexpr std::size_t kCorners = 3;
    if (triangles.size() < kCorners) {
        return std::nullopt;
    }
    const Grid grid = sampleGrid(data.settings);
    const float reach = std::max(margin, 0.0f);
    Vec2 low(std::numeric_limits<float>::max());
    Vec2 high(std::numeric_limits<float>::lowest());
    for (const Vec3& corner : triangles) {
        low = glm::min(low, Vec2(corner.x, corner.z));
        high = glm::max(high, Vec2(corner.x, corner.z));
    }
    const auto first = [&](float at) {
        return std::max(static_cast<int>(std::ceil((at - reach) / grid.step)), 0);
    };
    const auto last = [&](float at) {
        return std::min(static_cast<int>(std::floor((at + reach) / grid.step)), grid.side - 1);
    };
    const TerrainRegion area{
        .x = first(low.x),
        .z = first(low.y),
        .width = last(high.x) - first(low.x) + 1,
        .height = last(high.y) - first(low.y) + 1,
    };
    if (area.width <= 0 || area.height <= 0) {
        return std::nullopt;
    }
    const auto count = static_cast<std::size_t>(area.width * area.height);
    // Есть ли у меша поверхность над землёй, под ней и вообще над отсчётом.
    std::vector<std::uint8_t> above(count, 0);
    std::vector<std::uint8_t> below(count, 0);
    std::vector<std::uint8_t> under(count, 0);
    constexpr float kFlat = 1e-9f;
    for (std::size_t i = 0; i + kCorners <= triangles.size(); i += kCorners) {
        const Vec3& a = triangles[i];
        const Vec3& b = triangles[i + 1];
        const Vec3& c = triangles[i + 2];
        // Площадь проекции на XZ; у стены отвесно вниз она ноль - стену
        // отсчёт не видит, а видит крышу и дно.
        const float doubled = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
        if (std::abs(doubled) < kFlat) {
            continue;
        }
        const int x0 = std::max(static_cast<int>(std::ceil(std::min({a.x, b.x, c.x}) / grid.step)), area.x);
        const int x1 = std::min(
            static_cast<int>(std::floor(std::max({a.x, b.x, c.x}) / grid.step)),
            area.x + area.width - 1
        );
        const int z0 = std::max(static_cast<int>(std::ceil(std::min({a.z, b.z, c.z}) / grid.step)), area.z);
        const int z1 = std::min(
            static_cast<int>(std::floor(std::max({a.z, b.z, c.z}) / grid.step)),
            area.z + area.height - 1
        );
        for (int z = z0; z <= z1; ++z) {
            for (int x = x0; x <= x1; ++x) {
                const Vec2 point = grid.position(x, z);
                const float u = ((b.x - point.x) * (c.z - point.y) - (c.x - point.x) * (b.z - point.y)) / doubled;
                const float v = ((c.x - point.x) * (a.z - point.y) - (a.x - point.x) * (c.z - point.y)) / doubled;
                const float w = 1.0f - u - v;
                if (u < 0.0f || v < 0.0f || w < 0.0f) {
                    continue;
                }
                const float meshHeight = u * a.y + v * b.y + w * c.y;
                const float ground = terrainHeight(
                    data.settings,
                    data.heights[static_cast<std::size_t>(z * grid.side + x)]
                );
                const auto index = static_cast<std::size_t>((z - area.z) * area.width + x - area.x);
                under[index] = 1;
                (meshHeight > ground ? above : below)[index] = 1;
            }
        }
    }
    // Отсчёты, которых касается правка, с запасом margin вокруг.
    const int radius = static_cast<int>(std::ceil(reach / grid.step));
    std::vector<std::uint8_t> touched(count, 0);
    for (int row = 0; row < area.height; ++row) {
        for (int column = 0; column < area.width; ++column) {
            const auto index = static_cast<std::size_t>(row * area.width + column);
            if (cut ? !(above[index] && below[index]) : !under[index]) {
                continue;
            }
            for (int dz = -radius; dz <= radius; ++dz) {
                for (int dx = -radius; dx <= radius; ++dx) {
                    const int nx = column + dx;
                    const int nz = row + dz;
                    const float distance = glm::length(Vec2(static_cast<float>(dx), static_cast<float>(dz)))
                                           * grid.step;
                    if (nx >= 0 && nz >= 0 && nx < area.width && nz < area.height && distance <= reach) {
                        touched[static_cast<std::size_t>(nz * area.width + nx)] = 1;
                    }
                }
            }
        }
    }
    TerrainHoleEdit edit{.region = area, .holes = std::vector<std::uint8_t>(count)};
    for (int row = 0; row < area.height; ++row) {
        for (int column = 0; column < area.width; ++column) {
            const auto index = static_cast<std::size_t>(row * area.width + column);
            const bool hole = data.holes[static_cast<std::size_t>((area.z + row) * grid.side + area.x + column)]
                              == kTerrainHole;
            edit.holes[index] = (touched[index] ? cut : hole) ? std::uint8_t{1} : std::uint8_t{0};
        }
    }

    return edit;
}

} // namespace yqlora::editor
