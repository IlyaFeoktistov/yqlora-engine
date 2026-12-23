#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

#include <optional>
#include <vector>

namespace yqlora::editor {

// Шрифт: его запасные шрифты по порядку (настройки импорта).
class FontInspector final : public ResourceKindInspector {
public:
    void reset() override;
    void draw(EditorContext& context, ResourceId id) override;

private:
    // Правка списка запасных; nullopt - ещё не начата.
    std::optional<std::vector<ResourceId>> m_fallbacks;
};

} // namespace yqlora::editor
