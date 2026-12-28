#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

#include "yqlora/terrain/TerrainData.hpp"

#include <optional>

namespace yqlora::editor {

// Ландшафт .yterrain: размер, сетка, диапазон высот и слои. Смена сетки
// пересчитывает все карты, поэтому правка копится и уходит в ресурс по
// кнопке "Применить" (TerrainEditing::changeSettings).
class TerrainInspector final : public ResourceKindInspector {
public:
    void reset() override
    {
        m_pending.reset();
    }

    void draw(EditorContext& context, ResourceId id) override;

private:
    std::optional<TerrainSettings> m_pending;
};

} // namespace yqlora::editor
