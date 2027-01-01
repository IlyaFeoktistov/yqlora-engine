#include "yqlora/editor/ui/panels/FoliagePanel.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/ResourceField.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/FoliageEditing.hpp"
#include "yqlora/foliage/Foliage.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <imgui.h>

#include <string>
#include <vector>

namespace yqlora::editor {

namespace {

struct ToolButton {
    FoliageTool tool;
    const char* icon;
};

constexpr ToolButton kTools[] = {
    {FoliageTool::Paint, icons::kFoliagePaint},
    {FoliageTool::Erase, icons::kFoliageErase},
};

constexpr float kButtonSpacing = 2.0f;
constexpr float kMaxSpacing = 100.0f;
constexpr float kMaxScale = 100.0f;
constexpr float kMaxSlopeDegrees = 90.0f;
constexpr float kHeightLimit = 100000.0f;
constexpr float kDragSpeed = 0.1f;
constexpr float kScaleDragSpeed = 0.01f;
constexpr float kSlopeDragSpeed = 0.5f;

std::string toolKey(FoliageTool tool, const char* part)
{
    return std::string("editor.foliage.") + part + "." + std::string(enumName(tool));
}

void fieldHelp(const char* key)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::SetTooltip("%s", tr(key).c_str());
    }
}

// Имя вида - имя файла его префаба, иначе номер.
std::string kindName(const EditorSession& session, const FoliageKind& kind, std::size_t index)
{
    const auto& project = session.project();
    const auto path = project && kind.prefab.id != 0 ? project->resources().path(kind.prefab.id) : std::nullopt;

    return path ? toUtf8(path->stem()) : tr("editor.foliage.kind") + " " + std::to_string(index + 1);
}

// Виды экземпляров на выбор кисти и поле нового вида.
void drawKinds(EditorContext& context, const Foliage& foliage)
{
    EditorSession& session = context.session;
    FoliageEditing& editing = session.foliageEditing();
    editing.panelFrame = ImGui::GetFrameCount();
    const std::vector<FoliageKind>& kinds = foliage.current()->kinds;
    if (kinds.empty()) {
        ImGui::TextWrapped("%s", tr("editor.foliage.noKinds").c_str());
    } else if (ImGui::BeginListBox(tr("editor.foliage.kindList").c_str())) {
        for (std::size_t kind = 0; kind < kinds.size(); ++kind) {
            ImGui::PushID(static_cast<int>(kind));
            if (ImGui::Selectable(kindName(session, kinds[kind], kind).c_str(), editing.brush.kind == kind)) {
                editing.brush.kind = static_cast<std::uint32_t>(kind);
            }
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }
    ResourceRef added{};
    ImGui::TextUnformatted(tr("editor.foliage.addKind").c_str());
    fieldHelp("editor.foliage.addKindHelp");
    if (resourceField(kinds::kPrefab, {}, added, propertyEditorContext(context)) && added.id != 0) {
        // Смена видов заменяет ресурс: kinds после неё недействителен.
        std::vector<FoliageKind> changed = kinds;
        const auto fresh = static_cast<std::uint32_t>(changed.size());
        changed.push_back({.prefab = {added.id}});
        if (editing.changeKinds(foliage.data.id, std::move(changed))) {
            session.resourceEditing().finish();
            editing.brush.kind = fresh;
        }
    }
}

// Пределы рисования: склон и высота поверхности.
void drawRules(FoliageBrush& brush)
{
    if (!ImGui::CollapsingHeader(tr("editor.foliage.rules").c_str())) {
        return;
    }
    ImGui::Checkbox(tr("editor.foliage.bySlope").c_str(), &brush.bySlope);
    fieldHelp("editor.foliage.bySlopeHelp");
    if (brush.bySlope) {
        ImGui::DragFloatRange2(
            tr("editor.foliage.slopeRange").c_str(),
            &brush.minSlope,
            &brush.maxSlope,
            kSlopeDragSpeed,
            0.0f,
            kMaxSlopeDegrees,
            "%.0f"
        );
    }
    ImGui::Checkbox(tr("editor.foliage.byHeight").c_str(), &brush.byHeight);
    fieldHelp("editor.foliage.byHeightHelp");
    if (brush.byHeight) {
        ImGui::DragFloatRange2(
            tr("editor.foliage.heightRange").c_str(),
            &brush.minHeight,
            &brush.maxHeight,
            kDragSpeed,
            -kHeightLimit,
            kHeightLimit,
            "%.1f"
        );
    }
}

} // namespace

void FoliagePanel::draw(EditorContext& context)
{
    if (!beginWindow(context)) {
        ImGui::End();

        return;
    }
    EditorSession& session = context.session;
    FoliageEditing& editing = session.foliageEditing();
    const Foliage* foliage = editing.target();
    if (!foliage) {
        ImGui::TextWrapped("%s", tr("editor.foliage.noTarget").c_str());
        if (!session.playing() && session.project() && ImGui::Button(tr("editor.foliage.create").c_str())) {
            createFoliage(session);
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
        const bool same = editing.active && editing.tool == button.tool;
        if (iconButton(button.icon, same)) {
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

    FoliageBrush& brush = editing.brush;
    ImGui::SliderFloat(
        tr("editor.foliage.radius").c_str(),
        &brush.radius,
        kMinFoliageBrushRadius,
        kMaxFoliageBrushRadius,
        "%.2f",
        ImGuiSliderFlags_Logarithmic
    );
    fieldHelp("editor.foliage.radiusHelp");
    if (editing.tool == FoliageTool::Paint) {
        ImGui::DragFloat(
            tr("editor.foliage.density").c_str(),
            &brush.density,
            kDragSpeed,
            0.0f,
            kMaxFoliageDensity,
            "%.1f"
        );
        fieldHelp("editor.foliage.densityHelp");
        ImGui::DragFloat(tr("editor.foliage.spacing").c_str(), &brush.spacing, kDragSpeed, 0.0f, kMaxSpacing, "%.2f");
        fieldHelp("editor.foliage.spacingHelp");
        ImGui::DragFloatRange2(
            tr("editor.foliage.scale").c_str(),
            &brush.minScale,
            &brush.maxScale,
            kScaleDragSpeed,
            kScaleDragSpeed,
            kMaxScale,
            "%.2f"
        );
        fieldHelp("editor.foliage.scaleHelp");
        ImGui::Checkbox(tr("editor.foliage.randomYaw").c_str(), &brush.randomYaw);
        fieldHelp("editor.foliage.randomYawHelp");
        ImGui::Checkbox(tr("editor.foliage.alignToNormal").c_str(), &brush.alignToNormal);
        fieldHelp("editor.foliage.alignToNormalHelp");
        drawRules(brush);
    } else {
        ImGui::Checkbox(tr("editor.foliage.allKinds").c_str(), &brush.allKinds);
        fieldHelp("editor.foliage.allKindsHelp");
    }
    ImGui::Separator();
    drawKinds(context, *foliage);
    ImGui::Separator();
    ImGui::TextWrapped("%s", tr(editing.active ? "editor.foliage.hint" : "editor.foliage.off").c_str());
    ImGui::End();
}

} // namespace yqlora::editor
