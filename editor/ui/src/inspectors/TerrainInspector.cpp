#include "yqlora/editor/ui/inspectors/TerrainInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/core/EditorHost.hpp"
#include "yqlora/editor/ui/inspectors/RecordResourceInspector.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/TerrainEditing.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/import/HeightImage.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <imgui.h>

#include <string>

namespace yqlora::editor {

namespace {

// Расширение фильтра диалога - без точки.
const std::string_view kPngFilter = kHeightImagePngExtension.substr(1);

// Подсказка по наведению.
void itemHelp(const char* key)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::SetTooltip("%s", tr(key).c_str());
    }
}

// Путь выбран без расширения - PNG.
std::filesystem::path withPng(std::filesystem::path file)
{
    if (file.extension().empty()) {
        file += kHeightImagePngExtension;
    }

    return file;
}

void report(bool done, const std::string& error, const std::filesystem::path& file)
{
    if (!done) {
        log::error("Terrain map '{}': {}", toUtf8(file), error);
    }
}

// Ввод и вывод карт высот и весов слоёв.
void drawMaps(EditorContext& context, ResourceId id, const TerrainData& data)
{
    EditorSession& session = context.session;
    if (session.playing() || !session.project()) {
        return;
    }
    const std::filesystem::path start = session.project()->directory();
    ImGui::Separator();
    ImGui::TextUnformatted(tr("editor.terrain.maps").c_str());
    itemHelp("editor.terrain.mapsHelp");
    if (ImGui::Button(tr("editor.terrain.importHeights").c_str())) {
        context.host.showFileDialog(start, [&session, id](std::optional<std::filesystem::path> file) {
            std::string error;
            if (file) {
                report(session.terrainEditing().importHeights(id, *file, error), error, *file);
            }
        });
    }
    itemHelp("editor.terrain.importHeightsHelp");
    ImGui::SameLine();
    if (ImGui::Button(tr("editor.terrain.exportHeights").c_str())) {
        context.host.showSaveDialog(start, kPngFilter, [&session, id](std::optional<std::filesystem::path> file) {
            std::string error;
            if (file) {
                const std::filesystem::path path = withPng(*file);
                report(session.terrainEditing().exportHeights(id, path, error), error, path);
            }
        });
    }
    itemHelp("editor.terrain.exportHeightsHelp");
    const Project& project = *session.project();
    for (std::size_t layer = 0; layer < data.settings.layers.size(); ++layer) {
        ImGui::PushID(static_cast<int>(layer));
        const auto path = project.resources().path(data.settings.layers[layer].id);
        ImGui::TextUnformatted(path ? toUtf8(path->stem()).c_str() : "-");
        ImGui::SameLine();
        const int index = static_cast<int>(layer);
        if (ImGui::SmallButton(tr("editor.terrain.importWeights").c_str())) {
            context.host.showFileDialog(
                start,
                [&session, id, index](std::optional<std::filesystem::path> file) {
                    std::string error;
                    if (file) {
                        report(session.terrainEditing().importWeights(id, index, *file, error), error, *file);
                    }
                },
                kPngFilter
            );
        }
        itemHelp("editor.terrain.importWeightsHelp");
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("editor.terrain.exportWeights").c_str())) {
            context.host
                .showSaveDialog(start, kPngFilter, [&session, id, index](std::optional<std::filesystem::path> file) {
                    std::string error;
                    if (file) {
                        const std::filesystem::path chosen = withPng(*file);
                        report(session.terrainEditing().exportWeights(id, index, chosen, error), error, chosen);
                    }
                });
        }
        itemHelp("editor.terrain.exportWeightsHelp");
        ImGui::PopID();
    }
}

} // namespace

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
    drawMaps(context, id, *data);
}

} // namespace yqlora::editor
