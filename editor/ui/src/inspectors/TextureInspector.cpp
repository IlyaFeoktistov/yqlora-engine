#include "yqlora/editor/ui/inspectors/TextureInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/core/EditorHost.hpp"
#include "yqlora/editor/ui/widgets/EnumCombo.hpp"

#include "yqlora/editor/TextureInspection.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/render/Renderer.hpp"

#include <imgui.h>

#include <algorithm>
#include <string>

namespace yqlora::editor {

namespace {

// Превью не выше этой доли ширины панели.
constexpr float kPreviewMaxAspect = 1.0f;

} // namespace

void drawTexturePreview(EditorContext& context, ResourceId id, std::uint64_t revision, const TextureData& texture)
{
    ImGui::Spacing();
    ImGui::Text("%s: %d x %d", tr("editor.resource.size").c_str(), texture.width, texture.height);
    const UiTexture ui = context.host.renderer().uiTexture(id, revision, texture);
    const float width = ImGui::GetContentRegionAvail().x;
    const float aspect = static_cast<float>(texture.height) / static_cast<float>(texture.width);
    const float height = width * std::min(aspect, kPreviewMaxAspect);
    const float shownWidth = height / aspect;
    ImGui::Image(
        static_cast<ImTextureID>(ui.id),
        ImVec2(shownWidth, height),
        ImVec2(ui.uv0.x, ui.uv0.y),
        ImVec2(ui.uv1.x, ui.uv1.y)
    );
}

namespace {

// Подсказка key у последнего элемента при наведении.
void tooltip(const char* key)
{
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", tr(key).c_str());
    }
}

// Границы разреза на девять частей: левая, верхняя, правая, нижняя.
void drawSliceBorders(SliceBorders& slice)
{
    int sides[] = {slice.left, slice.top, slice.right, slice.bottom};
    if (ImGui::InputInt4(tr("editor.resource.slice").c_str(), sides)) {
        slice = {
            .left = std::max(sides[0], 0),
            .top = std::max(sides[1], 0),
            .right = std::max(sides[2], 0),
            .bottom = std::max(sides[3], 0),
        };
    }
    tooltip("editor.resource.sliceHelp");
}

} // namespace

void TextureInspector::reset()
{
    m_import.reset();
}

void TextureInspector::draw(EditorContext& context, ResourceId id)
{
    const auto inspection = inspectTexture(context.session, id);
    if (!inspection) {
        return;
    }
    if (!m_import) {
        m_import = inspection->import;
    }
    drawTexturePreview(context, id, inspection->texture.revision, *inspection->texture.data);

    ImGui::SeparatorText(tr("editor.resource.import").c_str());
    ImGui::BeginDisabled(!inspection->editable);
    TextureSampling& sampling = m_import->sampling;
    enumCombo(tr("editor.resource.usage").c_str(), m_import->usage);
    tooltip("editor.resource.usageHelp");
    // Карта нормалей и маска - всегда данные, не цвет.
    ImGui::BeginDisabled(m_import->usage != TextureUsage::Color);
    enumCombo(tr("editor.resource.colorSpace").c_str(), sampling.colorSpace);
    ImGui::EndDisabled();
    enumCombo(tr("editor.resource.filter").c_str(), sampling.filter);
    enumCombo(tr("editor.resource.wrap").c_str(), sampling.wrap);
    ImGui::Checkbox(tr("editor.resource.mipmaps").c_str(), &sampling.mipmaps);
    ImGui::Checkbox(tr("editor.resource.compress").c_str(), &m_import->compress);
    tooltip("editor.resource.compressHelp");
    drawSliceBorders(m_import->slice);
    ImGui::EndDisabled();
    if (!inspection->editable) {
        return;
    }
    switch (importButtons(*m_import != inspection->import)) {
    case ImportAction::Apply: applyTextureImport(context.session, id, *m_import); break;
    case ImportAction::Revert: m_import = inspection->import; break;
    case ImportAction::None: break;
    }
}

} // namespace yqlora::editor
