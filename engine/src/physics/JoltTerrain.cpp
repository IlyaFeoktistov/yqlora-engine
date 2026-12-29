// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

#include "yqlora/physics/JoltTerrain.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/physics/JoltMath.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainSurface.hpp"

#include <Jolt/Core/TempAllocator.h>

#include <algorithm>
#include <vector>

namespace yqlora {

namespace {

// Блок формы высот Jolt в отсчётах: меньше - точнее отсечение, больше -
// меньше памяти.
constexpr int kTerrainShapeBlockSize = 2;

float sampleHeight(const TerrainData& data, std::size_t sample)
{
    return data.holes[sample] == kTerrainHole ? JPH::HeightFieldShapeConstants::cNoCollisionValue
                                              : terrainHeight(data.settings, data.heights[sample]);
}

int roundDown(int value, int step)
{
    return value / step * step;
}

int roundUp(int value, int step)
{
    return (value + step - 1) / step * step;
}

// Высоты и дыры области отсчётов: Jolt меняет их только блоками, поэтому
// область расширяется до блоков формы; отсчёты за краем данных (добивка
// Jolt до блока) остаются, как были.
void updateHeights(JPH::HeightFieldShape& shape, const TerrainData& data, const TerrainRegion& region)
{
    const int block = static_cast<int>(shape.GetBlockSize());
    const int shapeSamples = static_cast<int>(shape.GetSampleCount());
    const int samples = terrainSamples(data.settings);
    const int x0 = roundDown(region.x, block);
    const int z0 = roundDown(region.z, block);
    const int x1 = std::min(roundUp(region.x + region.width, block), shapeSamples);
    const int z1 = std::min(roundUp(region.z + region.height, block), shapeSamples);
    const int width = x1 - x0;
    const int height = z1 - z0;
    if (width <= 0 || height <= 0) {
        return;
    }
    std::vector<float> heights(static_cast<std::size_t>(width * height));
    shape.GetHeights(x0, z0, width, height, heights.data(), width);
    for (int z = z0; z < std::min(z1, samples); ++z) {
        for (int x = x0; x < std::min(x1, samples); ++x) {
            heights[static_cast<std::size_t>((z - z0) * width + x - x0)] = sampleHeight(
                data,
                static_cast<std::size_t>(z * samples + x)
            );
        }
    }
    JPH::TempAllocatorMalloc allocator;
    shape.SetHeights(x0, z0, width, height, heights.data(), width, allocator);
}

// Клетки, чьи середины могут лежать в текселях весов region.
TerrainRegion cellsOfTexels(const TerrainSettings& settings, const TerrainRegion& region)
{
    const float cellsPerTexel = static_cast<float>(settings.resolution) / static_cast<float>(settings.weightResolution);
    const auto first = [&](int texel) {
        return std::clamp(static_cast<int>(static_cast<float>(texel) * cellsPerTexel) - 1, 0, settings.resolution);
    };
    const auto last = [&](int texel) {
        return std::clamp(static_cast<int>(static_cast<float>(texel) * cellsPerTexel) + 1, 0, settings.resolution);
    };
    const int x0 = first(region.x);
    const int z0 = first(region.z);

    return {
        .x = x0,
        .z = z0,
        .width = last(region.x + region.width) - x0,
        .height = last(region.z + region.height) - z0,
    };
}

void updateMaterials(JPH::HeightFieldShape& shape, const TerrainData& data, const TerrainRegion& texels)
{
    const TerrainRegion cells = cellsOfTexels(data.settings, texels);
    const std::vector<std::uint8_t> layers = terrainCellLayers(data, cells);
    if (layers.empty() || cells.width <= 0 || cells.height <= 0) {
        return;
    }
    JPH::TempAllocatorMalloc allocator;
    shape.SetMaterials(cells.x, cells.z, cells.width, cells.height, layers.data(), cells.width, nullptr, allocator);
}

} // namespace

JPH::Ref<JPH::HeightFieldShape> joltTerrainShape(
    const TerrainData& data,
    const Vec3& scale,
    std::span<const JPH::PhysicsMaterial* const> layerMaterials,
    const JPH::PhysicsMaterial* fallback
)
{
    const TerrainSettings& settings = data.settings;
    const int samples = terrainSamples(settings);
    // Отсчётов на сторону - кратно блоку: Jolt 5.7 при подсчёте точности
    // читает целые блоки. Добавленный ряд и столбец - за краем ландшафта и
    // без столкновений.
    // TODO: в Jolt это исправлено после 5.7.0 (jrouwe/JoltPhysics#2249) -
    // с его выходом добивку убрать.
    const int padded = roundUp(samples, kTerrainShapeBlockSize);
    std::vector<float> heights(
        static_cast<std::size_t>(padded) * static_cast<std::size_t>(padded),
        JPH::HeightFieldShapeConstants::cNoCollisionValue
    );
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            heights[static_cast<std::size_t>(z * padded + x)] = sampleHeight(
                data,
                static_cast<std::size_t>(z * samples + x)
            );
        }
    }
    const int cells = settings.resolution;
    const int paddedCells = padded - 1;
    JPH::PhysicsMaterialList materials;
    std::vector<std::uint8_t> cellMaterials(static_cast<std::size_t>(paddedCells * paddedCells), 0);
    if (!data.weights.empty() && !layerMaterials.empty()) {
        for (const JPH::PhysicsMaterial* material : layerMaterials) {
            materials.push_back(material);
        }
        const std::vector<std::uint8_t> layers = terrainCellLayers(
            data,
            {.x = 0, .z = 0, .width = cells, .height = cells}
        );
        for (int z = 0; z < cells; ++z) {
            std::copy_n(layers.begin() + z * cells, cells, cellMaterials.begin() + z * paddedCells);
        }
    } else {
        materials.push_back(fallback);
    }
    const float spacing = settings.size / static_cast<float>(cells);
    JPH::HeightFieldShapeSettings shapeSettings(
        heights.data(),
        JPH::Vec3::sZero(),
        toJolt(Vec3(spacing * scale.x, scale.y, spacing * scale.z)),
        static_cast<JPH::uint32>(padded),
        cellMaterials.data(),
        materials
    );
    shapeSettings.mBlockSize = kTerrainShapeBlockSize;
    shapeSettings.mMinHeightValue = settings.minHeight;
    shapeSettings.mMaxHeightValue = settings.maxHeight;
    // Точность не хуже шага 16-битных высот самого ландшафта.
    const float step = (settings.maxHeight - settings.minHeight) / static_cast<float>(kMaxTerrainHeightValue);
    shapeSettings.mBitsPerSample = shapeSettings.CalculateBitsPerSampleForError(step);
    const JPH::ShapeSettings::ShapeResult result = shapeSettings.Create();
    if (result.HasError()) {
        log::error("Physics: the terrain shape is not made: {}", result.GetError().c_str());

        return nullptr;
    }

    return JPH::Ref<JPH::HeightFieldShape>(static_cast<JPH::HeightFieldShape*>(result.Get().GetPtr()));
}

void updateJoltTerrainShape(JPH::HeightFieldShape& shape, const TerrainData& data, const TerrainEdit& edit)
{
    switch (edit.map) {
    case TerrainMapKind::Heights:
    case TerrainMapKind::Holes: updateHeights(shape, data, edit.region); break;
    case TerrainMapKind::Weights: updateMaterials(shape, data, edit.region); break;
    // Мелочь не сталкивается.
    case TerrainMapKind::Details: break;
    }
}

JPH::AABox terrainEditBox(const TerrainData& data, const Vec3& scale, const TerrainEdit& edit)
{
    const TerrainSettings& settings = data.settings;
    const int side = edit.map == TerrainMapKind::Weights ? settings.weightResolution : settings.resolution;
    const float step = settings.size / static_cast<float>(side);
    const Vec3 low(
        static_cast<float>(edit.region.x - 1) * step,
        settings.minHeight,
        static_cast<float>(edit.region.z - 1) * step
    );
    const Vec3 high(
        static_cast<float>(edit.region.x + edit.region.width + 1) * step,
        settings.maxHeight,
        static_cast<float>(edit.region.z + edit.region.height + 1) * step
    );

    return {toJolt(low * scale), toJolt(high * scale)};
}

} // namespace yqlora
