#include "yqlora/editor/ui/dialogs/GameBuildDialog.hpp"

#include "yqlora/editor/GameBuild.hpp"
#include "yqlora/i18n/Translate.hpp"

#include <imgui.h>

#include <string>

namespace yqlora::editor {

namespace {

// Ширина полосы хода в высотах строки: подпись шага помещается и на русском.
constexpr float kProgressWidthInLines = 24.0f;

const char* stepKey(GameBuildStep step)
{
    switch (step) {
    case GameBuildStep::Scripts: return "editor.gameBuild.scripts";
    case GameBuildStep::Resources: return "editor.gameBuild.resources";
    case GameBuildStep::Folder: return "editor.gameBuild.folder";
    }

    return "editor.gameBuild.folder";
}

} // namespace

void GameBuildDialog::draw(GameBuild& build)
{
    const std::string title = tr("editor.gameBuild.title") + "###GameBuild";
    const bool building = build.building();
    if (building && !m_open) {
        ImGui::OpenPopup(title.c_str());
        m_open = true;
    }
    if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        m_open = building && m_open;

        return;
    }
    if (!building) {
        m_open = false;
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();

        return;
    }
    const GameBuildProgress progress = build.progress();
    ImGui::TextUnformatted(tr(stepKey(progress.step)).c_str());
    ImGui::ProgressBar(progress.fraction, {ImGui::GetTextLineHeight() * kProgressWidthInLines, 0.0f});
    if (ImGui::Button(tr("editor.common.cancel").c_str())) {
        build.requestStop();
    }
    ImGui::EndPopup();
}

} // namespace yqlora::editor
