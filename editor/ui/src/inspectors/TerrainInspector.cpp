#include "yqlora/editor/ui/inspectors/TerrainInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/inspectors/RecordResourceInspector.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/TerrainEditing.hpp"
#include "yqlora/resource/ResourceCache.hpp"

namespace yqlora::editor {

void TerrainInspector::draw(EditorContext& context, ResourceId id)
{
    const auto* data = context.session.resources().find<TerrainData>(id);
    if (!data) {
        return;
    }
    const TerrainSettings& shown = m_pending ? *m_pending : data->settings;
    drawResourceRecord(
        context,
        id,
        recordProperty<TerrainSettings>(),
        PropertyStorage<TerrainSettings>::store(shown),
        [&](const RecordValue& edited) {
            m_pending = PropertyStorage<TerrainSettings>::load(edited);
        }
    );
    const bool changed = m_pending && *m_pending != data->settings;
    switch (importButtons(changed)) {
    case ImportAction::Apply:
        if (m_pending && context.session.terrainEditing().changeSettings(id, *m_pending)) {
            m_pending.reset();
        }
        break;
    case ImportAction::Revert: m_pending.reset(); break;
    case ImportAction::None: break;
    }
}

} // namespace yqlora::editor
