#include "yqlora/editor/ui/panels/TerrainPanel.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/EditorSettings.hpp"
#include "yqlora/editor/TerrainEditing.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainData.hpp"

#include <imgui.h>

#include <string>

namespace yqlora::editor {

namespace {

struct ToolButton {
    TerrainTool tool;
    const char* icon;
};

constexpr ToolButton kTools[] = {
    {TerrainTool::Raise, icons::kTerrainRaise},
    {TerrainTool::Lower, icons::kTerrainLower},
    {TerrainTool::Smooth, icons::kTerrainSmooth},
    {TerrainTool::Flatten, icons::kTerrainFlatten},
    {TerrainTool::SetHeight, icons::kTerrainSetHeight},
    {TerrainTool::Paint, icons::kTerrainPaint},
    {TerrainTool::CutHoles, icons::kTerrainCutHoles},
    {TerrainTool::FillHoles, icons::kTerrainFillHoles},
};

constexpr float kButtonSpacing = 2.0f;

std::string toolKey(TerrainTool tool, const char* part)
{
    return std::string("editor.terrain.") + part + "." + std::string(enumName(tool));
}

// Подсказка поля по наведению.
void fieldHelp(const char* key)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::SetTooltip("%s", tr(key).c_str());
    }
}

// Имя слоя - имя его файла; пустой слот - прочерк.
std::string layerName(const EditorSession& session, const Ref<TerrainLayerData>& layer)
{
    const auto& project = session.project();
    const auto path = project && layer.id != 0 ? project->resources().path(layer.id) : std::nullopt;

    return path ? toUtf8(path->stem()) : std::string("-");
}

} // namespace

void TerrainPanel::draw(EditorContext& context)
{
    if (!beginWindow(context)) {
        ImGui::End();

        return;
    }
    EditorSession& session = context.session;
    TerrainEditing& editing = session.terrainEditing();
    const Terrain* terrain = editing.target();
    if (!terrain) {
        ImGui::TextWrapped("%s", tr("editor.terrain.noTarget").c_str());
        if (!session.playing() && session.project() && ImGui::Button(tr("editor.terrain.create").c_str())) {
            createTerrain(session, context.settings.snap);
        }
        ImGui::End();

        return;
    }

    for (std::size_t i = 0; i < std::size(kTools); ++i) {
        const ToolButton& button = kTools[i];
        if (i > 0) {
            ImGui::SameLine(0.0f, kButtonSpacing);
        }
        ImGui::PushID(static_cast<int>(i));
        if (iconButton(button.icon, editing.active && editing.tool == button.tool)) {
            const bool same = editing.active && editing.tool == button.tool;
            editing.endStroke();
            editing.tool = button.tool;
            editing.active = !same;
        }
        ImGui::PopID();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
            ImGui::SetTooltip(
                "%s\n%s",
                tr(toolKey(button.tool, "tool")).c_str(),
                tr(toolKey(button.tool, "toolHelp")).c_str()
            );
        }
    }

    TerrainBrush& brush = editing.brush;
    ImGui::SliderFloat(
        tr("editor.terrain.radius").c_str(),
        &brush.radius,
        kMinTerrainBrushRadius,
        kMaxTerrainBrushRadius,
        "%.2f",
        ImGuiSliderFlags_Logarithmic
    );
    fieldHelp("editor.terrain.radiusHelp");
    ImGui::SliderFloat(tr("editor.terrain.strength").c_str(), &brush.strength, 0.0f, 1.0f);
    fieldHelp("editor.terrain.strengthHelp");
    ImGui::SliderFloat(tr("editor.terrain.falloff").c_str(), &brush.falloff, 0.0f, 1.0f);
    fieldHelp("editor.terrain.falloffHelp");
    const TerrainSettings& settings = terrain->terrainData()->settings;
    if (editing.tool == TerrainTool::SetHeight) {
        ImGui::DragFloat(
            tr("editor.terrain.height").c_str(),
            &brush.height,
            0.1f,
            settings.minHeight,
            settings.maxHeight,
            "%.2f"
        );
        fieldHelp("editor.terrain.heightHelp");
    }
    if (editing.tool == TerrainTool::Paint) {
        if (settings.layers.empty()) {
            ImGui::TextWrapped("%s", tr("editor.terrain.noLayers").c_str());
        } else if (ImGui::BeginListBox(tr("editor.terrain.layer").c_str())) {
            for (std::size_t layer = 0; layer < settings.layers.size(); ++layer) {
                ImGui::PushID(static_cast<int>(layer));
                const bool chosen = brush.layer == static_cast<int>(layer);
                if (ImGui::Selectable(layerName(session, settings.layers[layer]).c_str(), chosen)) {
                    brush.layer = static_cast<int>(layer);
                }
                ImGui::PopID();
            }
            ImGui::EndListBox();
        }
    }
    ImGui::Separator();
    ImGui::TextWrapped("%s", tr(editing.active ? "editor.terrain.hint" : "editor.terrain.off").c_str());
    ImGui::End();
}

} // namespace yqlora::editor
