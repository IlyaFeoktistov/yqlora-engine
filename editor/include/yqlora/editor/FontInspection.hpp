#pragma once

#include "yqlora/resource/ResourceId.hpp"

#include <optional>
#include <vector>

namespace yqlora::editor {

class EditorSession;

// Что инспектор шрифта показывает: его запасные шрифты, как они записаны в
// .meta (у встроенного - его собственные, только для чтения).
struct FontInspection {
    std::vector<ResourceId> fallbacks;
    // Настройки импорта можно менять (isResourceFile).
    bool editable = false;
};

// nullopt, если id - не шрифт или шрифт не загрузился.
std::optional<FontInspection> inspectFont(EditorSession& session, ResourceId id);

// См. applyImportSettings в ResourceInspection.hpp.
bool applyFontImport(EditorSession& session, ResourceId id, const std::vector<ResourceId>& fallbacks);

} // namespace yqlora::editor
