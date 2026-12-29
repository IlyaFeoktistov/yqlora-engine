#pragma once

#include "yqlora/import/HeightImage.hpp"

namespace yqlora {
struct TerrainData;
} // namespace yqlora

namespace yqlora::editor {

// Карты ландшафта как картинки других программ. Верх картинки - к +Z
// ландшафта, левый край - к его углу (0, 0) по X.

// Высоты: отсчёт на точку, 0..65535 - диапазон высот ландшафта, как в
// самом ландшафте.
HeightImage terrainHeightImage(const TerrainData& data);
// Высоты из картинки любого размера: по прямой между её точками, 0..65535 -
// на диапазон высот ландшафта. false - картинка пуста.
bool applyTerrainHeightImage(TerrainData& data, const HeightImage& image);

// Вес слоя layer, тексель на точку. Пусто (0 x 0), если слоя нет.
WeightImage terrainWeightImage(const TerrainData& data, int layer);
// Вес слоя layer из картинки любого размера (по прямой между точками);
// остальные слои делят остаток в прежней пропорции, а если у них не было
// веса - остаток уходит соседнему слою. false - слоя нет или картинка
// пуста.
bool applyTerrainWeightImage(TerrainData& data, int layer, const WeightImage& image);

} // namespace yqlora::editor
