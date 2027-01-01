#include "yqlora/editor/ui/dialogs/RopeDialog.hpp"

#include "yqlora/editor/ui/widgets/WorldPointField.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/physics/Rope.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <string>
#include <utility>

namespace yqlora::editor {

namespace {

constexpr ImVec2 kWindowSize(440.0f, 0.0f);
constexpr float kDragSpeed = 0.01f;
constexpr float kMaxSlack = 10.0f;
constexpr float kMaxRopeSize = 10.0f;

} // namespace

void RopeDialog::draw(EditorSession& session)
{
    const std::string title = tr("editor.rope.title") + "###Rope";
    if (m_points.picking(session)) {
        session.pointPick().showGuide({m_settings.start, m_settings.end});

        return;
    }
    if (std::exchange(m_requested, false) || m_points.takeReopen()) {
        ImGui::OpenPopup(title.c_str());
    }
    ImGui::SetNextWindowSize(kWindowSize, ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    // Путь верёвки виден в окне сцены, пока окно открыто.
    session.pointPick().showGuide({m_settings.start, m_settings.end});

    ImGui::InputText(tr("editor.rope.name").c_str(), &m_settings.name);
    m_points.field("editor.rope.start", m_settings.start, session);
    m_points.field("editor.rope.end", m_settings.end, session);
    ImGui::DragFloat(tr("editor.rope.slack").c_str(), &m_settings.slack, kDragSpeed, 0.0f, kMaxSlack);
    ImGui::DragFloat(tr("editor.rope.radius").c_str(), &m_settings.radius, kDragSpeed, kMinRopeSize, kMaxRopeSize);
    ImGui::DragFloat(
        tr("editor.rope.segmentLength").c_str(),
        &m_settings.segmentLength,
        kDragSpeed,
        kMinRopeSize,
        kMaxRopeSize
    );
    ImGui::Checkbox(tr("editor.rope.attachStart").c_str(), &m_settings.attachStart);
    ImGui::Checkbox(tr("editor.rope.attachEnd").c_str(), &m_settings.attachEnd);
    ImGui::TextDisabled("%s", tr("editor.rope.hint").c_str());

    ImGui::BeginDisabled(m_settings.name.empty());
    if (ImGui::Button(tr("editor.rope.create").c_str()) && createRope(session, m_settings)) {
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
