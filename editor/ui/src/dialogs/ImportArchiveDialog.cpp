#include "yqlora/editor/ui/dialogs/ImportArchiveDialog.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/i18n/Translate.hpp"

#include <imgui.h>

#include <algorithm>
#include <string>

namespace yqlora::editor {

namespace {

// Таблица файлов: столько строк видно без прокрутки окна.
constexpr float kVisibleRows = 14.0f;
constexpr float kWidthInLines = 36.0f;

} // namespace

void ImportArchiveDialog::open(
    const std::filesystem::path& file,
    const std::filesystem::path& folder,
    EditorSession& session
)
{
    if (!session.project()) {
        return;
    }
    std::string error;
    m_archive = ExportArchive::open(file, error);
    m_plan = m_archive ? planImport(*m_archive, *session.project(), folder, error) : std::nullopt;
    if (!m_plan) {
        log::error("Archive '{}' is not imported: {}", toUtf8(file), error);
        m_archive.reset();

        return;
    }
    m_openRequested = true;
}

void ImportArchiveDialog::draw(EditorSession& session)
{
    const std::string title = tr("editor.import.title") + "###ImportArchive";
    if (m_openRequested) {
        ImGui::OpenPopup(title.c_str());
        m_openRequested = false;
    }
    if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    if (!m_plan || !session.project()) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();

        return;
    }
    const std::string folder = m_plan->folder.empty() ? tr("editor.import.projectRoot") : toGenericUtf8(m_plan->folder);
    ImGui::Text("%s %s", tr("editor.import.into").c_str(), folder.c_str());
    const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
    const ImVec2 size(ImGui::GetTextLineHeight() * kWidthInLines, lineHeight * kVisibleRows);
    if (ImGui::BeginTable(
            "##files",
            2,
            ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV,
            size
        )) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(tr("editor.import.file").c_str());
        ImGui::TableSetupColumn(tr("editor.import.action").c_str());
        ImGui::TableHeadersRow();
        for (const ImportItem& item : m_plan->items) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(toGenericUtf8(item.target).c_str());
            ImGui::TableNextColumn();
            if (item.skipped) {
                ImGui::TextDisabled("%s", tr(importStatusKey(item)).c_str());
            } else {
                ImGui::TextUnformatted(tr(importStatusKey(item)).c_str());
            }
        }
        ImGui::EndTable();
    }
    const bool nothing = std::ranges::all_of(m_plan->items, &ImportItem::skipped);
    ImGui::BeginDisabled(nothing);
    if (ImGui::Button(tr("editor.import.apply").c_str())) {
        std::string error;
        if (applyImport(*m_archive, *m_plan, *session.project(), error)) {
            session.refreshResources();
            log::info("Archive imported into '{}'", folder);
        } else {
            log::error("Archive is not imported: {}", error);
        }
        m_archive.reset();
        m_plan.reset();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("editor.common.cancel").c_str()) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        m_archive.reset();
        m_plan.reset();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace yqlora::editor
