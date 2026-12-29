#include "yqlora/terrain/TerrainEditing.hpp"

#include "yqlora/terrain/TerrainData.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Область внутри карты со стороной side и значений ровно на неё.
bool fits(const TerrainRegion& region, int side, std::size_t values)
{
    const bool inside = region.x >= 0 && region.z >= 0 && region.width > 0 && region.height > 0
                        && region.x + region.width <= side && region.z + region.height <= side;

    return inside && values == static_cast<std::size_t>(region.width) * static_cast<std::size_t>(region.height);
}

// Для каждого значения области: (номер в карте со стороной side, номер в
// значениях).
template <typename Each>
void forEachInRegion(const TerrainRegion& region, int side, Each&& each)
{
    for (int row = 0; row < region.height; ++row) {
        for (int column = 0; column < region.width; ++column) {
            each(
                static_cast<std::size_t>((region.z + row) * side + region.x + column),
                static_cast<std::size_t>(row * region.width + column)
            );
        }
    }
}

// Вес слоя layer в текселе texel становится target, остальные делят
// остаток в прежней пропорции; сумма - kFullTerrainWeight.
void setTexelWeight(std::vector<std::vector<std::uint8_t>>& weights, std::size_t layer, std::size_t texel, int target)
{
    const std::size_t count = weights.size();
    if (count == 1) {
        weights[0][texel] = kFullTerrainWeight;

        return;
    }
    const int rest = kFullTerrainWeight - target;
    int others = 0;
    for (std::size_t other = 0; other < count; ++other) {
        if (other != layer) {
            others += weights[other][texel];
        }
    }
    weights[layer][texel] = static_cast<std::uint8_t>(target);
    if (others == 0) {
        // Остальные были пусты: остаток - первому другому слою.
        const std::size_t heir = layer == 0 ? 1 : 0;
        weights[heir][texel] = static_cast<std::uint8_t>(rest);

        return;
    }
    // Остаток округления - самому тяжёлому из остальных.
    std::size_t largest = layer == 0 ? 1 : 0;
    for (std::size_t other = 0; other < count; ++other) {
        if (other != layer && weights[other][texel] > weights[largest][texel]) {
            largest = other;
        }
    }
    int given = 0;
    for (std::size_t other = 0; other < count; ++other) {
        if (other == layer) {
            continue;
        }
        const int share = weights[other][texel] * rest / others;
        weights[other][texel] = static_cast<std::uint8_t>(share);
        given += share;
    }
    weights[largest][texel] = static_cast<std::uint8_t>(weights[largest][texel] + rest - given);
}

} // namespace

bool setTerrainHeights(TerrainData& data, const TerrainRegion& region, std::span<const float> heights)
{
    const int samples = terrainSamples(data.settings);
    if (!fits(region, samples, heights.size())) {
        return false;
    }
    forEachInRegion(region, samples, [&](std::size_t sample, std::size_t value) {
        data.heights[sample] = terrainHeightValue(data.settings, heights[value]);
    });

    return true;
}

bool setTerrainHoles(TerrainData& data, const TerrainRegion& region, std::span<const std::uint8_t> holes)
{
    const int samples = terrainSamples(data.settings);
    if (!fits(region, samples, holes.size())) {
        return false;
    }
    forEachInRegion(region, samples, [&](std::size_t sample, std::size_t value) {
        data.holes[sample] = holes[value] != 0 ? kTerrainHole : std::uint8_t{0};
    });

    return true;
}

bool setTerrainLayerWeights(TerrainData& data, int layer, const TerrainRegion& region, std::span<const float> weights)
{
    if (layer < 0 || static_cast<std::size_t>(layer) >= data.weights.size()
        || !fits(region, data.settings.weightResolution, weights.size())) {
        return false;
    }
    forEachInRegion(region, data.settings.weightResolution, [&](std::size_t texel, std::size_t value) {
        const float share = std::clamp(weights[value], 0.0f, 1.0f);
        const auto target = static_cast<int>(std::round(share * static_cast<float>(kFullTerrainWeight)));
        setTexelWeight(data.weights, static_cast<std::size_t>(layer), texel, target);
    });

    return true;
}

bool setTerrainDetailDensity(TerrainData& data, int kind, const TerrainRegion& region, std::span<const float> densities)
{
    if (kind < 0 || static_cast<std::size_t>(kind) >= data.densities.size()
        || !fits(region, data.settings.detailResolution, densities.size())) {
        return false;
    }
    std::vector<std::uint8_t>& map = data.densities[static_cast<std::size_t>(kind)];
    forEachInRegion(region, data.settings.detailResolution, [&](std::size_t texel, std::size_t value) {
        const float share = std::clamp(densities[value], 0.0f, 1.0f);
        map[texel] = static_cast<std::uint8_t>(std::round(share * static_cast<float>(kFullTerrainDensity)));
    });

    return true;
}

void TerrainEditLog::add(TerrainMapKind map, const TerrainRegion& region)
{
    m_entries.push_back({.revision = ++m_revision, .edit = {.map = map, .region = region}});
    if (m_entries.size() > kMaxEdits) {
        m_entries.pop_front();
    }
}

std::optional<std::vector<TerrainEdit>> TerrainEditLog::since(std::uint64_t seen) const
{
    std::vector<TerrainEdit> edits;
    if (seen >= m_revision) {
        return edits;
    }
    if (m_entries.empty() || seen + 1 < m_entries.front().revision) {
        return std::nullopt;
    }
    for (const Entry& entry : m_entries) {
        if (entry.revision > seen) {
            edits.push_back(entry.edit);
        }
    }

    return edits;
}

} // namespace yqlora
