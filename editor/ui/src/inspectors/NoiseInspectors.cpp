#include "yqlora/editor/ui/inspectors/NoiseInspectors.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/inspectors/RecordResourceInspector.hpp"
#include "yqlora/editor/ui/inspectors/TextureInspector.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyTable.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/NoiseTextureEditing.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/reflection/Record.hpp"

#include <imgui.h>

namespace yqlora::editor {

void NoiseInspector::reset()
{
    m_previewRevision = 0;
}

void NoiseInspector::draw(EditorContext& context, ResourceId id)
{
    ResourceEditing& editing = context.session.resourceEditing();
    const auto noise = context.session.resources().get<NoiseData>(id);
    if (!noise) {
        return;
    }
    if (noise.revision != m_previewRevision) {
        m_preview = noisePreview(noise.data->settings);
        m_previewRevision = noise.revision;
    }
    drawTexturePreview(context, id, m_previewRevision, m_preview);
    drawResourceRecord(
        context,
        id,
        recordProperty<NoiseSettings>(),
        PropertyStorage<NoiseSettings>::store(noise.data->settings),
        [&](const RecordValue& edited) {
            const NoiseSettings settings = PropertyStorage<NoiseSettings>::load(edited);
            editing.change<NoiseData>(id, [&](NoiseData& changed) {
                changed.settings = settings;
            });
        }
    );
}

void NoiseTextureInspector::draw(EditorContext& context, ResourceId id)
{
    NoiseTextureEditing& editing = context.session.noiseTextureEditing();
    const auto texture = context.session.resources().get<TextureData>(id);
    if (texture) {
        drawTexturePreview(context, id, texture.revision, *texture.data);
    }
    const NoiseTextureSettings* settings = editing.settings(id);
    if (!settings) {
        return;
    }
    const PropertyResult result = drawRecordTable(
        propertyEditorContext(context),
        recordProperty<NoiseTextureSettings>(),
        PropertyStorage<NoiseTextureSettings>::store(*settings)
    );
    if (result.changed) {
        editing.change(id, PropertyStorage<NoiseTextureSettings>::load(std::get<RecordValue>(result.value)));
    }
    if (editing.pending() && !ImGui::IsAnyItemActive()) {
        editing.finish();
    }
}

} // namespace yqlora::editor
