#include "yqlora/editor/ui/inspectors/ThemeInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyTable.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/ui/Theme.hpp"

#include <imgui.h>

namespace yqlora::editor {

void ThemeInspector::reset()
{
}

void ThemeInspector::draw(EditorContext& context, ResourceId id)
{
    ResourceEditing& editing = context.session.resourceEditing();
    const ThemeData* material = editing.find<ThemeData>(id);
    if (!material) {
        return;
    }
    const Property& record = recordProperty<ThemeData>();
    const RecordValue value = PropertyStorage<ThemeData>::store(*material);
    ImGui::BeginDisabled(!editing.editable(id));
    const PropertyResult result = drawRecordTable(propertyEditorContext(context), record, value);
    ImGui::EndDisabled();
    if (result.changed) {
        const auto edited = PropertyStorage<ThemeData>::load(std::get<RecordValue>(result.value));
        editing.change<ThemeData>(id, [&](ThemeData& data) {
            data = edited;
        });
    }
    // Ползунок отпустили, значение ввели или выбрали: правка закончена.
    if (editing.pending() && !ImGui::IsAnyItemActive()) {
        editing.finish();
    }
}

} // namespace yqlora::editor
