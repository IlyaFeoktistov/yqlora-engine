#pragma once

#include "yqlora/editor/ui/core/EditorPanel.hpp"

namespace yqlora::editor {

// Панель "Растительность": кисть экземпляров выбранного узла с Foliage
// (рисовать, стирать), её размер, плотность и пределы, виды экземпляров и
// поле, куда перетаскивают префаб нового вида; щелчок по включённому
// инструменту выключает кисть. Без Foliage - кнопка "Создать
// растительность".
class FoliagePanel final : public EditorPanel {
public:
    const char* id() const override
    {
        return "Foliage";
    }

    const char* titleKey() const override
    {
        return "editor.window.foliage";
    }

    void draw(EditorContext& context) override;
};

} // namespace yqlora::editor
