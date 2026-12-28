#include "yqlora/editor/ui/inspectors/RecordResourceInspector.hpp"

#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyTable.hpp"

#include <imgui.h>

namespace yqlora::editor {

void drawResourceRecord(
    EditorContext& context,
    ResourceId id,
    const Property& record,
    const RecordValue& value,
    const std::function<void(const RecordValue&)>& apply
)
{
    ResourceEditing& editing = context.session.resourceEditing();
    ImGui::BeginDisabled(!editing.editable(id));
    const PropertyResult result = drawRecordTable(propertyEditorContext(context), record, value);
    ImGui::EndDisabled();
    if (result.changed) {
        apply(std::get<RecordValue>(result.value));
    }
    if (editing.pending() && !ImGui::IsAnyItemActive()) {
        editing.finish();
    }
}

} // namespace yqlora::editor
