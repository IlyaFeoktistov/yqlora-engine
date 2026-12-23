#include "yqlora/editor/TextureInspection.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ResourceInspection.hpp"
#include "yqlora/import/TextureImport.hpp"

namespace yqlora::editor {

std::optional<TextureInspection> inspectTexture(EditorSession& session, ResourceId id)
{
    const LoadedData<TextureData> texture = session.resources().get<TextureData>(id);
    if (!texture) {
        return std::nullopt;
    }

    if (!isResourceFile(session, id)) {
        return TextureInspection{
            .texture = texture,
            .import = {.sampling = texture.data->sampling, .slice = texture.data->slice},
            .editable = false
        };
    }

    return TextureInspection{
        .texture = texture,
        .import = textureImportFromJson(importSettingsOf(session, id)),
        .editable = true,
    };
}

bool applyTextureImport(EditorSession& session, ResourceId id, const TextureImport& settings)
{
    return applyImportSettings(session, id, toJson(settings));
}

} // namespace yqlora::editor
