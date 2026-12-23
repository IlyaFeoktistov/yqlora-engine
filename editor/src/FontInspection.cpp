#include "yqlora/editor/FontInspection.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ResourceInspection.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/text/FontData.hpp"
#include "yqlora/text/FontLoader.hpp"

namespace yqlora::editor {

std::optional<FontInspection> inspectFont(EditorSession& session, ResourceId id)
{
    const LoadedData<FontData> font = session.resources().get<FontData>(id);
    if (!font) {
        return std::nullopt;
    }
    if (!isResourceFile(session, id)) {
        return FontInspection{.fallbacks = font.data->fallbacks, .editable = false};
    }

    return FontInspection{.fallbacks = fontFallbacksFromJson(importSettingsOf(session, id)), .editable = true};
}

bool applyFontImport(EditorSession& session, ResourceId id, const std::vector<ResourceId>& fallbacks)
{
    return applyImportSettings(session, id, fontImportToJson(fallbacks));
}

} // namespace yqlora::editor
