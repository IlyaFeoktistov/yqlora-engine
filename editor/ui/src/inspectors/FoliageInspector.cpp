#include "yqlora/editor/ui/inspectors/FoliageInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/inspectors/RecordResourceInspector.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/FoliageEditing.hpp"
#include "yqlora/foliage/FoliageData.hpp"
#include "yqlora/i18n/Translate.hpp"

#include <imgui.h>

namespace yqlora::editor {

void FoliageInspector::draw(EditorContext& context, ResourceId id)
{
    const auto* data = context.session.resourceEditing().find<FoliageData>(id);
    if (!data) {
        return;
    }
    ImGui::Text("%s: %zu", tr("editor.foliage.instances").c_str(), data->instances.size());
    drawResourceRecord(
        context,
        id,
        recordProperty<FoliageData>(),
        PropertyStorage<FoliageData>::store(*data),
        [&](const RecordValue& edited) {
            context.session.foliageEditing().changeKinds(id, PropertyStorage<FoliageData>::load(edited).kinds);
        }
    );
}

} // namespace yqlora::editor
