#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/terrain/TerrainRegion.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {

struct TerrainData;

// Какая карта ландшафта изменилась.
enum class TerrainMapKind : std::uint8_t {
    Heights,
    Holes,
    Weights,
    // Плотности мелочи (область - в текселях карты плотности).
    Details,
};

struct TerrainEdit {
    TerrainMapKind map = TerrainMapKind::Heights;
    TerrainRegion region;

    bool operator==(const TerrainEdit&) const = default;
};

// Правки карт: false - область выходит за карту или значений не столько,
// сколько в ней отсчётов (width * height, строки вдоль +X), тогда ничего
// не меняется. Высоты - в метрах, прижимаются к диапазону ландшафта;
// дыры - не 0 значит дыра; вес слоя layer - 0..1 в текселях карты весов,
// остальные слои делят остаток в прежней пропорции (сумма весов - полная).
YQLORA_API bool setTerrainHeights(TerrainData& data, const TerrainRegion& region, std::span<const float> heights);
YQLORA_API bool setTerrainHoles(TerrainData& data, const TerrainRegion& region, std::span<const std::uint8_t> holes);
YQLORA_API bool setTerrainLayerWeights(
    TerrainData& data,
    int layer,
    const TerrainRegion& region,
    std::span<const float> weights
);
// Плотность вида мелочи kind 0..1 в текселях его карты плотности.
YQLORA_API bool setTerrainDetailDensity(
    TerrainData& data,
    int kind,
    const TerrainRegion& region,
    std::span<const float> densities
);

// Журнал правок ландшафта: копии карт (видеопамять, столкновения)
// догоняют его областями, а не перестраиваются целиком. Помнит последние
// kMaxEdits правок; кто отстал сильнее - перестраивается целиком.
class YQLORA_API TerrainEditLog {
public:
    static constexpr std::size_t kMaxEdits = 64;

    void add(TerrainMapKind map, const TerrainRegion& region);

    // Растёт с каждой правкой; 0 - правок не было.
    std::uint64_t revision() const
    {
        return m_revision;
    }

    // Правки после ревизии seen, по порядку; nullopt - журнал их уже не
    // помнит.
    std::optional<std::vector<TerrainEdit>> since(std::uint64_t seen) const;

private:
    struct Entry {
        std::uint64_t revision = 0;
        TerrainEdit edit;
    };

    std::deque<Entry> m_entries;
    std::uint64_t m_revision = 0;
};

} // namespace yqlora
