#pragma once

#include "yqlora/editor/ui/core/EditorPanel.hpp"

namespace yqlora::editor {

// Панель "Ландшафт": кисти выбранного ландшафта (поднять, опустить,
// сгладить, выровнять, задать высоту, слой, дыры) и их размер, сила и
// мягкость края; щелчок по включённой кисти выключает кисти. Без
// ландшафта - кнопка "Создать ландшафт".
class TerrainPanel final : public EditorPanel {
public:
    const char* id() const override
    {
        return "Terrain";
    }

    const char* titleKey() const override
    {
        return "editor.window.terrain";
    }

    void draw(EditorContext& context) override;
};

} // namespace yqlora::editor
