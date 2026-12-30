#include "yqlora/editor/ui/inspectors/ModelInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/ResourceIcons.hpp"
#include "yqlora/editor/ui/widgets/DragDrop.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ImpostorBaking.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/render/MeshData.hpp"

#include <imgui.h>

#include <cfloat>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace yqlora::editor {

namespace {

// Масштаб импорта: меньше - модель исчезла бы.
constexpr float kMinImportScale = 0.0001f;
constexpr float kImportScaleSpeed = 0.01f;
constexpr int kMeshColumns = 5;
// Доля треугольников уровня в процентах: от 1 % (меньше - пустой уровень) до всех.
constexpr float kMinLodPercent = 1.0f;
constexpr float kMaxLodPercent = 100.0f;
constexpr float kPercent = 100.0f;
constexpr float kLodScreenSpeed = 0.005f;
constexpr float kLodFieldWidth = 6.0f;
constexpr int kAnimationColumns = 3;
constexpr float kLoopWidth = 7.0f;
constexpr float kImpostorScreenSpeed = 0.002f;

void drawMeshes(const ModelInspection& inspection)
{
    ImGui::Spacing();
    ImGui::Text("%s: %zu", tr("editor.resource.nodes").c_str(), inspection.nodes);
    ImGui::SeparatorText(tr("editor.resource.meshes").c_str());
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("meshes", kMeshColumns, flags)) {
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(tr("editor.resource.vertices").c_str(), ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn(tr("editor.resource.triangles").c_str(), ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn(tr("editor.resource.submeshes").c_str(), ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn(tr("editor.resource.levels").c_str(), ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();
        for (const MeshSummary& mesh : inspection.meshes) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            const std::string label = std::string(resourceIcon(MeshData::kResourceKind)) + "  " + mesh.label;
            ImGui::Selectable(label.c_str(), false, ImGuiSelectableFlags_SpanAllColumns);
            resourceDragSource(mesh.id, label);
            ImGui::TableNextColumn();
            ImGui::Text("%zu", mesh.vertices);
            ImGui::TableNextColumn();
            ImGui::Text("%zu", mesh.triangles);
            ImGui::TableNextColumn();
            ImGui::Text("%zu", mesh.submeshes);
            ImGui::TableNextColumn();
            std::string levels;
            for (const std::size_t count : mesh.levelTriangles) {
                levels += (levels.empty() ? "" : " / ") + std::to_string(count);
            }
            ImGui::TextUnformatted(levels.empty() ? "-" : levels.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("%s", tr("editor.resource.dragHint").c_str());
}

// Анимации файла: имя (перетаскивается в список проигрывателя), длина,
// дорожки и цикл - настройка импорта.
void drawAnimations(const ModelInspection& inspection, ModelImport& import)
{
    if (inspection.animations.empty()) {
        return;
    }
    ImGui::SeparatorText(tr("editor.resource.animations").c_str());
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (!ImGui::BeginTable("animations", kAnimationColumns, flags)) {
        return;
    }
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(tr("editor.resource.length").c_str(), ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn(tr("editor.resource.loop").c_str(), ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableHeadersRow();
    for (std::size_t i = 0; i < inspection.animations.size(); ++i) {
        const AnimationSummary& animation = inspection.animations[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        const std::string label = std::string(resourceIcon(AnimationData::kResourceKind)) + "  " + animation.name;
        ImGui::Selectable(label.c_str(), false);
        resourceDragSource(animation.id, label);
        ImGui::TableNextColumn();
        ImGui::Text("%.2f s", animation.length);
        ImGui::TableNextColumn();
        if (i < import.animationLoops.size()) {
            AnimationLoop& loop = import.animationLoops[i].loop;
            const std::string_view current = enumName(loop);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * kLoopWidth);
            if (ImGui::BeginCombo("##loop", trOr("enum." + std::string(current), current).c_str())) {
                for (std::size_t v = 0; v < std::size(EnumNames<AnimationLoop>::names); ++v) {
                    const std::string_view name = EnumNames<AnimationLoop>::names[v];
                    if (ImGui::Selectable(trOr("enum." + std::string(name), name).c_str(), name == current)) {
                        loop = static_cast<AnimationLoop>(v);
                    }
                }
                ImGui::EndCombo();
            }
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

// Уровни детализации мешей модели: у каждого доля треугольников и порог
// размера на экране (0 - по ошибке упрощения).
void drawLods(std::vector<LodSetting>& lods)
{
    ImGui::TextUnformatted(tr("editor.resource.lods").c_str());
    ImGui::SetItemTooltip("%s", tr("editor.resource.lodsHelp").c_str());
    std::optional<std::size_t> removed;
    for (std::size_t i = 0; i < lods.size(); ++i) {
        LodSetting& level = lods[i];
        ImGui::PushID(static_cast<int>(i));
        if (iconButton(icons::kDelete, false)) {
            removed = i;
        }
        ImGui::SetItemTooltip("%s", tr("editor.resource.removeLod").c_str());
        ImGui::SameLine();
        ImGui::Text("%zu", i + 1);
        ImGui::SameLine();
        float percent = level.keep * kPercent;
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * kLodFieldWidth);
        if (ImGui::DragFloat(
                "##keep",
                &percent,
                1.0f,
                kMinLodPercent,
                kMaxLodPercent,
                "%.0f %%",
                ImGuiSliderFlags_AlwaysClamp
            )) {
            level.keep = percent / kPercent;
        }
        ImGui::SetItemTooltip("%s", tr("editor.resource.lodKeepHelp").c_str());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * kLodFieldWidth);
        const std::string automatic = tr("editor.resource.lodAuto");
        ImGui::DragFloat(
            "##screen",
            &level.screenSize,
            kLodScreenSpeed,
            0.0f,
            1.0f,
            level.screenSize == kAutoLodScreenSize ? automatic.c_str() : "%.3f",
            ImGuiSliderFlags_AlwaysClamp
        );
        ImGui::SetItemTooltip("%s", tr("editor.resource.lodScreenSizeHelp").c_str());
        ImGui::PopID();
    }
    if (removed) {
        lods.erase(lods.begin() + static_cast<std::ptrdiff_t>(*removed));
    }
    if (ImGui::Button(tr("editor.resource.addLod").c_str())) {
        // Новый уровень вдвое грубее последнего.
        lods.push_back({.keep = lods.empty() ? LodSetting{}.keep : lods.back().keep * LodSetting{}.keep});
    }
}

// Импостеры мешей модели: галочка и, когда она стоит, их настройки; ниже -
// идёт ли запекание.
void drawImpostor(EditorContext& context, ResourceId id, std::optional<ImpostorSettings>& impostor)
{
    bool enabled = impostor.has_value();
    if (ImGui::Checkbox(tr("editor.resource.impostor").c_str(), &enabled)) {
        impostor = enabled ? std::optional(ImpostorSettings{}) : std::nullopt;
    }
    ImGui::SetItemTooltip("%s", tr("editor.resource.impostorHelp").c_str());
    if (!impostor) {
        return;
    }
    ImGui::Indent();
    ImGui::SliderInt(
        tr("editor.resource.impostorFrames").c_str(),
        &impostor->frames,
        kMinImpostorFrames,
        kMaxImpostorFrames
    );
    ImGui::SetItemTooltip("%s", tr("editor.resource.impostorFramesHelp").c_str());
    ImGui::SliderInt(
        tr("editor.resource.impostorFrameSize").c_str(),
        &impostor->frameSize,
        kMinImpostorFrameSize,
        kMaxImpostorFrameSize
    );
    ImGui::SetItemTooltip("%s", tr("editor.resource.impostorFrameSizeHelp").c_str());
    ImGui::Checkbox(tr("editor.resource.impostorHemisphere").c_str(), &impostor->hemisphere);
    ImGui::SetItemTooltip("%s", tr("editor.resource.impostorHemisphereHelp").c_str());
    ImGui::DragFloat(
        tr("editor.resource.impostorScreenSize").c_str(),
        &impostor->screenSize,
        kImpostorScreenSpeed,
        0.0f,
        1.0f,
        "%.3f",
        ImGuiSliderFlags_AlwaysClamp
    );
    ImGui::SetItemTooltip("%s", tr("editor.resource.impostorScreenSizeHelp").c_str());
    const ImpostorBaking& baking = context.session.impostorBaking();
    if (baking.baking(id)) {
        ImGui::ProgressBar(baking.progress(), ImVec2(-FLT_MIN, 0.0f), tr("editor.resource.impostorBaking").c_str());
    }
    ImGui::Unindent();
}

} // namespace

void ModelInspector::reset()
{
    m_import.reset();
}

void ModelInspector::draw(EditorContext& context, ResourceId id)
{
    const auto inspection = inspectModel(context.session, id);
    if (!inspection) {
        return;
    }
    if (!m_import) {
        m_import = inspection->import;
    }
    drawMeshes(*inspection);
    drawAnimations(*inspection, *m_import);

    ImGui::SeparatorText(tr("editor.resource.import").c_str());
    ImGui::DragFloat(
        tr("editor.resource.scale").c_str(),
        &m_import->scale,
        kImportScaleSpeed,
        kMinImportScale,
        FLT_MAX,
        "%.4g",
        ImGuiSliderFlags_AlwaysClamp
    );
    drawLods(m_import->lods);
    drawImpostor(context, id, m_import->impostor);
    switch (importButtons(*m_import != inspection->import)) {
    case ImportAction::Apply: applyModelImport(context.session, id, *m_import); break;
    case ImportAction::Revert: m_import = inspection->import; break;
    case ImportAction::None: break;
    }
}

} // namespace yqlora::editor
