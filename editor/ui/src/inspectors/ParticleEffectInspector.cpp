#include "yqlora/editor/ui/inspectors/ParticleEffectInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyTable.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ParticleEffectEditing.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/particles/ParticleEffect.hpp"

#include <imgui.h>

#include <optional>
#include <string>

namespace yqlora::editor {

namespace {

// Подпись модуля: перевод particleModule.<тип>, без перевода - сам тип.
std::string moduleLabel(std::string_view type)
{
    return trOr("particleModule." + std::string(type), type);
}

} // namespace

void ParticleEffectInspector::reset()
{
}

void ParticleEffectInspector::draw(EditorContext& context, ResourceId id)
{
    ResourceEditing& editing = context.session.resourceEditing();
    const ParticleEffectData* found = editing.find<ParticleEffectData>(id);
    if (!found) {
        return;
    }
    ParticleEffectData effect = *found;
    bool changed = false;
    const PropertyEditorContext fields = propertyEditorContext(context);
    ImGui::BeginDisabled(!editing.editable(id));

    const Property& record = recordProperty<ParticleEffectData>();
    const PropertyResult top = drawRecordTable(fields, record, PropertyStorage<ParticleEffectData>::store(effect));
    if (top.changed) {
        auto modules = std::move(effect.modules);
        effect = PropertyStorage<ParticleEffectData>::load(std::get<RecordValue>(top.value));
        effect.modules = std::move(modules);
        changed = true;
    }

    ImGui::SeparatorText(tr("editor.particles.modules").c_str());
    std::optional<std::size_t> removed;
    for (std::size_t i = 0; i < effect.modules.size(); ++i) {
        ParticleModule& module = effect.modules[i];
        ImGui::PushID(static_cast<int>(i));
        changed = ImGui::Checkbox("##enabled", &module.enabled) || changed;
        ImGui::SameLine();
        const std::string label = moduleLabel(module.type);
        const bool open = ImGui::CollapsingHeader(label.c_str(), ImGuiTreeNodeFlags_AllowOverlap);
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight());
        if (ImGui::SmallButton(icons::kDelete)) {
            removed = i;
        }
        if (open) {
            if (const ParticleModuleType* type = moduleType(effect, i)) {
                const PropertyResult result = drawRecordTable(fields, *type->fields, module.fields);
                if (result.changed) {
                    module.fields = std::get<RecordValue>(result.value);
                    changed = true;
                }
            } else {
                ImGui::TextDisabled("%s", trFormat("editor.particles.unknownModule", module.type).c_str());
            }
        }
        ImGui::PopID();
    }
    if (removed) {
        removeModule(effect, *removed);
        changed = true;
    }

    const auto addable = modulesToAdd(effect);
    ImGui::BeginDisabled(addable.empty());
    const std::string add = std::string(icons::kAdd) + " " + tr("editor.particles.addModule");
    if (ImGui::Button(add.c_str(), ImVec2(-FLT_MIN, 0.0f))) {
        ImGui::OpenPopup("add module");
    }
    ImGui::EndDisabled();
    if (ImGui::BeginPopup("add module")) {
        for (const ParticleModuleType* type : addable) {
            if (ImGui::MenuItem(moduleLabel(type->name).c_str())) {
                addModule(effect, *type);
                changed = true;
            }
        }
        ImGui::EndPopup();
    }
    ImGui::EndDisabled();

    if (changed) {
        editing.change<ParticleEffectData>(id, [&](ParticleEffectData& data) {
            data = effect;
        });
    }
    // Ползунок отпустили, значение ввели или выбрали: правка закончена.
    if (editing.pending() && !ImGui::IsAnyItemActive()) {
        editing.finish();
    }
}

} // namespace yqlora::editor
