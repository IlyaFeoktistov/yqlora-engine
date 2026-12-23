#include "yqlora/editor/ui/inspectors/FontInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/ResourceField.hpp"

#include "yqlora/editor/FontInspection.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <imgui.h>

#include <cstddef>
#include <string>

namespace yqlora::editor {

void FontInspector::reset()
{
    m_fallbacks.reset();
}

void FontInspector::draw(EditorContext& context, ResourceId id)
{
    const auto inspection = inspectFont(context.session, id);
    if (!inspection) {
        return;
    }
    if (!m_fallbacks) {
        m_fallbacks = inspection->fallbacks;
    }

    ImGui::SeparatorText(tr("editor.resource.import").c_str());
    ImGui::TextUnformatted(tr("editor.resource.fallbacks").c_str());
    ImGui::SetItemTooltip("%s", tr("editor.resource.fallbacksHelp").c_str());
    ImGui::BeginDisabled(!inspection->editable);
    const PropertyEditorContext fields = propertyEditorContext(context);
    std::optional<std::size_t> removed;
    for (std::size_t i = 0; i < m_fallbacks->size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (iconButton(icons::kDelete, false)) {
            removed = i;
        }
        ImGui::SetItemTooltip("%s", tr("editor.resource.removeFallback").c_str());
        ImGui::SameLine();
        ResourceRef font{(*m_fallbacks)[i]};
        if (resourceField(kinds::kFont, {}, font, fields)) {
            (*m_fallbacks)[i] = font.id;
        }
        ImGui::PopID();
    }
    if (removed) {
        m_fallbacks->erase(m_fallbacks->begin() + static_cast<std::ptrdiff_t>(*removed));
    }
    if (ImGui::Button(tr("editor.resource.addFallback").c_str())) {
        m_fallbacks->push_back(0);
    }
    ImGui::EndDisabled();
    if (!inspection->editable) {
        return;
    }
    switch (importButtons(*m_fallbacks != inspection->fallbacks)) {
    case ImportAction::Apply: applyFontImport(context.session, id, *m_fallbacks); break;
    case ImportAction::Revert: m_fallbacks = inspection->fallbacks; break;
    case ImportAction::None: break;
    }
}

} // namespace yqlora::editor
