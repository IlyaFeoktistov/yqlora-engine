#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

namespace yqlora::editor {

// Тема интерфейса игрока: шрифт, кегль и стили частей элементов по
// состояниям, правятся как запись с записью в файл.
class ThemeInspector final : public ResourceKindInspector {
public:
    void reset() override;
    void draw(EditorContext& context, ResourceId id) override;
};

} // namespace yqlora::editor
