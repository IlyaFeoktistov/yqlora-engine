#include "yqlora/editor/ui/panels/AudioBusTreeView.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/widgets/NumberFields.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyTable.hpp"

#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/editor/AudioBusTree.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

#include <imgui.h>

#include <optional>
#include <string>

namespace yqlora::editor {

namespace {

// Громкость шины в заголовке строки: децибелы или "выключена".
std::string loudness(const AudioBus& bus)
{
    if (bus.mute) {
        return tr("editor.audio.muted");
    }

    return volumeText(bus.volume);
}

} // namespace

void drawAudioBusTree(EditorContext& context)
{
    EditorSession& session = context.session;
    const Property* property = audioBusesProperty(session);
    if (!property) {
        return;
    }
    std::vector<AudioBus> buses = projectAudioBuses(session);
    ImGui::SeparatorText(tr("editor.audio.buses").c_str());
    const PropertyEditorContext widgets = propertyEditorContext(context);
    std::optional<std::size_t> removed;
    for (const BusRow& row : audioBusTree(buses)) {
        const AudioBus& bus = buses[row.index];
        ImGui::PushID(static_cast<int>(row.index));
        const float indent = ImGui::GetStyle().IndentSpacing * static_cast<float>(row.depth);
        if (indent > 0.0f) {
            ImGui::Indent(indent);
        }
        const std::string header = bus.name + "  " + loudness(bus) + "###bus";
        if (ImGui::TreeNodeEx(header.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth)) {
            const RecordValue value = PropertyStorage<AudioBus>::store(bus);
            const PropertyResult result = drawRecordTable(widgets, *property, value);
            if (result.changed) {
                setAudioBus(session, row.index, PropertyStorage<AudioBus>::load(std::get<RecordValue>(result.value)));
            }
            context.mouseWrapping = context.mouseWrapping || result.dragging;
            ImGui::BeginDisabled(bus.name == kMasterBus);
            const std::string remove = std::string(icons::kDelete) + " " + tr("editor.audio.removeBus");
            if (ImGui::SmallButton(remove.c_str())) {
                removed = row.index;
            }
            ImGui::EndDisabled();
            ImGui::TreePop();
        }
        if (indent > 0.0f) {
            ImGui::Unindent(indent);
        }
        ImGui::PopID();
    }
    if (removed) {
        buses.erase(buses.begin() + static_cast<std::ptrdiff_t>(*removed));
        setAudioBuses(session, buses);
        session.finishEdit();
    }
    const std::string add = std::string(icons::kAdd) + " " + tr("editor.audio.addBus");
    if (ImGui::Button(add.c_str())) {
        AudioBus bus;
        bus.name = newAudioBusName(buses);
        bus.parent = std::string(kMasterBus);
        buses.push_back(std::move(bus));
        setAudioBuses(session, buses);
        session.finishEdit();
    }
}

} // namespace yqlora::editor
