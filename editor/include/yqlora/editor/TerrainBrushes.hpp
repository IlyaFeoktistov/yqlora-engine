#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/terrain/TerrainRegion.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace yqlora {
struct TerrainData;
} // namespace yqlora

namespace yqlora::editor {

// Инструмент панели "Ландшафт".
enum class TerrainTool : std::uint8_t {
    Raise,
    Lower,
    Smooth,
    Flatten,
    SetHeight,
    Paint,
    CutHoles,
    FillHoles,
};

// Кисть: круг radius метров в осях ландшафта, сила 0..1, falloff - доля
// радиуса у края, где сила плавно гаснет до нуля. height - высота для
// SetHeight, layer - слой для Paint.
struct TerrainBrush {
    float radius = 8.0f;
    float strength = 0.5f;
    float falloff = 0.5f;
    float height = 0.0f;
    int layer = 0;
};

inline constexpr float kMinTerrainBrushRadius = 0.25f;
inline constexpr float kMaxTerrainBrushRadius = 256.0f;
// Скорость кистей при силе 1 в середине: подъём в метрах за секунду, доля
// пути к цели за секунду у сглаживания и выравнивания (больше 1 - к цели
// почти сразу), вес слоя за секунду у краски.
inline constexpr float kTerrainRaiseRate = 4.0f;
inline constexpr float kTerrainBlendRate = 6.0f;
inline constexpr float kTerrainPaintRate = 3.0f;

// Сила кисти на расстоянии distance от середины, 0..1 (без strength).
float terrainBrushWeight(const TerrainBrush& brush, float distance);

// Новые высоты отсчётов под кистью с серединой center (оси ландшафта, x и
// z метров) за seconds секунд: Raise, Lower, Smooth, Flatten (к target),
// SetHeight (к brush.height). nullopt - кисть вне ландшафта или инструмент
// не про высоты.
struct TerrainHeightEdit {
    TerrainRegion region;
    std::vector<float> heights;
};

std::optional<TerrainHeightEdit> sculptTerrain(
    const TerrainData& data,
    TerrainTool tool,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds,
    float target = 0.0f
);

// Новые веса слоя brush.layer в текселях под кистью за seconds секунд.
struct TerrainWeightEdit {
    TerrainRegion region;
    std::vector<float> weights;
};

std::optional<TerrainWeightEdit> paintTerrain(
    const TerrainData& data,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds
);

// Дыры отсчётов под кистью: cut - вырезать там, где сила кисти больше
// половины, иначе засыпать; остальные отсчёты области как были.
struct TerrainHoleEdit {
    TerrainRegion region;
    std::vector<std::uint8_t> holes;
};

std::optional<TerrainHoleEdit> holeTerrain(
    const TerrainData& data,
    const TerrainBrush& brush,
    const Vec2& center,
    bool cut
);

} // namespace yqlora::editor

YQLORA_ENUM_NAMES(
    yqlora::editor::TerrainTool,
    "Raise",
    "Lower",
    "Smooth",
    "Flatten",
    "SetHeight",
    "Paint",
    "CutHoles",
    "FillHoles"
)
