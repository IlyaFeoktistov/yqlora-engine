#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

namespace yqlora::editor {

// Растительность .yfoliage: виды экземпляров (префаб, тени, дальность,
// сдвиг детализации) и число экземпляров. Смена видов сразу уходит в
// ресурс: экземпляры следуют за своими видами, а модели нового префаба
// получают импостеры (FoliageEditing::changeKinds).
class FoliageInspector final : public ResourceKindInspector {
public:
    void reset() override
    {
    }

    void draw(EditorContext& context, ResourceId id) override;
};

} // namespace yqlora::editor
