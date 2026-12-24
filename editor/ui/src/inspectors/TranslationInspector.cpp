#include "yqlora/editor/ui/inspectors/TranslationInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyTable.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/i18n/Translation.hpp"

#include <imgui.h>

namespace yqlora::editor {

void TranslationInspector::reset()
{
}

void TranslationInspector::draw(EditorContext& context, ResourceId id)
{
    ResourceEditing& editing = context.session.resourceEditing();
    const TranslationData* translation = editing.find<TranslationData>(id);
    if (!translation) {
        return;
    }
    const Property& record = recordProperty<TranslationData>();
    const RecordValue value = PropertyStorage<TranslationData>::store(*translation);
    ImGui::BeginDisabled(!editing.editable(id));
    const PropertyResult result = drawRecordTable(propertyEditorContext(context), record, value);
    ImGui::EndDisabled();
    if (result.changed) {
        const auto edited = PropertyStorage<TranslationData>::load(std::get<RecordValue>(result.value));
        editing.change<TranslationData>(id, [&](TranslationData& data) {
            data = edited;
        });
    }
    // Ползунок отпустили, значение ввели или выбрали: правка закончена.
    if (editing.pending() && !ImGui::IsAnyItemActive()) {
        editing.finish();
    }
}

} // namespace yqlora::editor
