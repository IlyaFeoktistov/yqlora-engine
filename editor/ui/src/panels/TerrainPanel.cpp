#include "yqlora/editor/ui/panels/TerrainPanel.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/ResourceField.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/EditorSettings.hpp"
#include "yqlora/editor/TerrainEditing.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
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
    {TerrainTool::Terrace, icons::kTerrainTerrace},
    {TerrainTool::ThermalErosion, icons::kTerrainThermal},
    {TerrainTool::HydraulicErosion, icons::kTerrainHydraulic},
    {TerrainTool::Noise, icons::kTerrainNoise},
    {TerrainTool::Paint, icons::kTerrainPaint},
    {TerrainTool::CutHoles, icons::kTerrainCutHoles},
    {TerrainTool::FillHoles, icons::kTerrainFillHoles},
    {TerrainTool::PaintDetails, icons::kTerrainPaintDetails},
    {TerrainTool::EraseDetails, icons::kTerrainEraseDetails},
};

constexpr float kButtonSpacing = 2.0f;
// Пределы полей кисти.
constexpr float kMaxTerraceStep = 100.0f;
constexpr float kMaxSlopeDegrees = 90.0f;
constexpr float kMaxStampRotation = 180.0f;
constexpr float kDragSpeed = 0.1f;
constexpr float kSlopeDragSpeed = 0.5f;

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

// Правила краски: склон, высота, слой, поверх которого не красить.
// Имя вида мелочи в списке: имя файла его меша, иначе номер.
std::string detailName(const EditorSession& session, const TerrainDetail& detail, std::size_t index)
{
    const auto& project = session.project();
    const auto path = project && detail.mesh.id != 0 ? project->resources().path(detail.mesh.id) : std::nullopt;

    return path ? toUtf8(path->stem()) : tr("editor.terrain.detail") + " " + std::to_string(index + 1);
}

// Выбор вида мелочи кисти; видов нет - подсказка, где их завести.
void drawDetailKinds(const EditorSession& session, TerrainBrush& brush, const TerrainSettings& settings)
{
    if (settings.details.empty()) {
        ImGui::TextWrapped("%s", tr("editor.terrain.noDetails").c_str());

        return;
    }
    if (ImGui::BeginListBox(tr("editor.terrain.detailKind").c_str())) {
        for (std::size_t kind = 0; kind < settings.details.size(); ++kind) {
            ImGui::PushID(static_cast<int>(kind));
            if (ImGui::Selectable(
                    detailName(session, settings.details[kind], kind).c_str(),
                    brush.detail == static_cast<int>(kind)
                )) {
                brush.detail = static_cast<int>(kind);
            }
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }
}

void drawRules(EditorSession& session, TerrainPaintRule& rule, const TerrainSettings& settings)
{
    if (!ImGui::CollapsingHeader(tr("editor.terrain.rules").c_str())) {
        return;
    }
    ImGui::Checkbox(tr("editor.terrain.bySlope").c_str(), &rule.bySlope);
    fieldHelp("editor.terrain.bySlopeHelp");
    if (rule.bySlope) {
        ImGui::DragFloatRange2(
            tr("editor.terrain.slopeRange").c_str(),
            &rule.minSlope,
            &rule.maxSlope,
            kSlopeDragSpeed,
            0.0f,
            kMaxSlopeDegrees,
            "%.0f"
        );
    }
    ImGui::Checkbox(tr("editor.terrain.byHeight").c_str(), &rule.byHeight);
    fieldHelp("editor.terrain.byHeightHelp");
    if (rule.byHeight) {
        ImGui::DragFloatRange2(
            tr("editor.terrain.heightRange").c_str(),
            &rule.minHeight,
            &rule.maxHeight,
            kDragSpeed,
            settings.minHeight,
            settings.maxHeight,
            "%.1f"
        );
    }
    const bool none = rule.avoidLayer < 0 || static_cast<std::size_t>(rule.avoidLayer) >= settings.layers.size();
    const std::string current = none ? tr("editor.terrain.anyLayer")
                                     : layerName(session, settings.layers[static_cast<std::size_t>(rule.avoidLayer)]);
    if (ImGui::BeginCombo(tr("editor.terrain.avoidLayer").c_str(), current.c_str())) {
        if (ImGui::Selectable(tr("editor.terrain.anyLayer").c_str(), none)) {
            rule.avoidLayer = kNoTerrainLayer;
        }
        for (std::size_t layer = 0; layer < settings.layers.size(); ++layer) {
            ImGui::PushID(static_cast<int>(layer));
            if (ImGui::Selectable(
                    layerName(session, settings.layers[layer]).c_str(),
                    rule.avoidLayer == static_cast<int>(layer)
                )) {
                rule.avoidLayer = static_cast<int>(layer);
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    fieldHelp("editor.terrain.avoidLayerHelp");
}

// Дыры по мешам выделенных веток - когда выделены меши.
void drawMeshHoles(EditorSession& session)
{
    TerrainEditing& editing = session.terrainEditing();
    if (session.playing() || !editing.selectionHasMeshes()) {
        return;
    }
    ImGui::Separator();
    ImGui::TextUnformatted(tr("editor.terrain.meshHoles").c_str());
    fieldHelp("editor.terrain.meshHolesHelp");
    ImGui::DragFloat(
        tr("editor.terrain.holeMargin").c_str(),
        &editing.holeMargin,
        kDragSpeed,
        0.0f,
        kMaxTerrainBrushRadius,
        "%.2f"
    );
    fieldHelp("editor.terrain.holeMarginHelp");
    if (ImGui::Button(tr("editor.terrain.cutByMesh").c_str())) {
        editing.holesByMeshes(true);
    }
    fieldHelp("editor.terrain.cutByMeshHelp");
    ImGui::SameLine();
    if (ImGui::Button(tr("editor.terrain.fillUnderMesh").c_str())) {
        editing.holesByMeshes(false);
    }
    fieldHelp("editor.terrain.fillUnderMeshHelp");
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
    editing.panelFrame = ImGui::GetFrameCount();
    const Terrain* terrain = editing.target();
    if (!terrain) {
        ImGui::TextWrapped("%s", tr("editor.terrain.noTarget").c_str());
        if (!session.playing() && session.project() && ImGui::Button(tr("editor.terrain.create").c_str())) {
            createTerrain(session, context.settings.snap);
        }
        drawMeshHoles(session);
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
    if (editing.tool == TerrainTool::Terrace) {
        ImGui::DragFloat(
            tr("editor.terrain.terraceStep").c_str(),
            &brush.terraceStep,
            kDragSpeed,
            kMinTerrainBrushRadius,
            kMaxTerraceStep,
            "%.2f"
        );
        fieldHelp("editor.terrain.terraceStepHelp");
        ImGui::SliderFloat(tr("editor.terrain.terraceFlat").c_str(), &brush.terraceFlat, 0.0f, 1.0f);
        fieldHelp("editor.terrain.terraceFlatHelp");
    }
    if (editing.tool == TerrainTool::ThermalErosion) {
        ImGui::SliderFloat(
            tr("editor.terrain.reposeAngle").c_str(),
            &brush.reposeAngle,
            0.0f,
            kMaxSlopeDegrees,
            "%.0f"
        );
        fieldHelp("editor.terrain.reposeAngleHelp");
    }
    if (editing.tool == TerrainTool::Noise) {
        ImGui::TextUnformatted(tr("editor.terrain.noise").c_str());
        fieldHelp("editor.terrain.noiseHelp");
        ResourceRef noise{editing.noise};
        if (resourceField(kinds::kNoise, {}, noise, propertyEditorContext(context))) {
            editing.noise = noise.id;
        }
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
        drawRules(session, brush.rule, settings);
    }
    if (editing.tool == TerrainTool::PaintDetails || editing.tool == TerrainTool::EraseDetails) {
        drawDetailKinds(session, brush, settings);
        if (editing.tool == TerrainTool::PaintDetails) {
            drawRules(session, brush.rule, settings);
        }
    }
    ImGui::Separator();
    ImGui::TextUnformatted(tr("editor.terrain.stamp").c_str());
    fieldHelp("editor.terrain.stampHelp");
    ResourceRef stamp{editing.stampTexture};
    if (resourceField(kinds::kTexture, {}, stamp, propertyEditorContext(context))) {
        editing.stampTexture = stamp.id;
    }
    if (editing.stampTexture != 0) {
        ImGui::SliderFloat(
            tr("editor.terrain.stampRotation").c_str(),
            &brush.stampRotation,
            -kMaxStampRotation,
            kMaxStampRotation,
            "%.0f"
        );
        fieldHelp("editor.terrain.stampRotationHelp");
    }
    ImGui::Separator();
    ImGui::TextWrapped("%s", tr(editing.active ? "editor.terrain.hint" : "editor.terrain.off").c_str());
    drawMeshHoles(session);
    ImGui::End();
}

} // namespace yqlora::editor
