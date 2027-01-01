#include "yqlora/editor/ui/dialogs/VehicleDialog.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/reflection/Property.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <string>
#include <utility>

namespace yqlora::editor {

namespace {

constexpr ImVec2 kWindowSize(380.0f, 0.0f);

std::string presetLabel(VehiclePreset preset)
{
    const std::string_view name = enumName(preset);

    return trOr(enumValueLabelKey(name), name);
}

} // namespace

void VehicleDialog::draw(EditorSession& session, const SnapSettings& snap)
{
    const std::string title = tr("editor.vehicle.title") + "###Vehicle";
    if (std::exchange(m_requested, false)) {
        ImGui::OpenPopup(title.c_str());
    }
    ImGui::SetNextWindowSize(kWindowSize, ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::InputText(tr("editor.vehicle.name").c_str(), &m_settings.name);
    if (ImGui::BeginCombo(tr("editor.vehicle.preset").c_str(), presetLabel(m_settings.preset).c_str())) {
        for (const std::string_view name : EnumNames<VehiclePreset>::names) {
            const VehiclePreset preset = *enumFromName<VehiclePreset>(name);
            if (ImGui::Selectable(presetLabel(preset).c_str(), preset == m_settings.preset)) {
                m_settings.preset = preset;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::TextDisabled("%s", tr("editor.vehicle.hint").c_str());

    ImGui::BeginDisabled(m_settings.name.empty());
    if (ImGui::Button(tr("editor.vehicle.create").c_str()) && createVehicle(session, m_settings, snap)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("editor.common.cancel").c_str()) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace yqlora::editor
