#include "yqlora/editor/ui/widgets/ChoiceFields.hpp"

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/editor/ResourceChoices.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/input/InputSettings.hpp"
#include "yqlora/navigation/NavigationSettings.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <string>
#include <vector>

namespace yqlora::editor {

namespace {

// Подпись значения перечисления на языке редактора; без перевода - его имя.
std::string enumValueLabel(const std::string& name)
{
    return trOr(enumValueLabelKey(name), name);
}

} // namespace

bool enumCombo(const Property& property, EnumValue& value)
{
    const auto& names = property.enumNames();
    const auto current = static_cast<std::size_t>(value.value);
    const std::string preview = value.value >= 0 && current < names.size() ? enumValueLabel(names[current])
                                                                           : std::to_string(value.value);

    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##value", preview.c_str())) {
        for (std::size_t i = 0; i < names.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            const bool selected = ImGui::Selectable(enumValueLabel(names[i]).c_str(), i == current);
            ImGui::PopID();
            if (selected) {
                value.value = static_cast<int>(i);
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    return changed;
}

bool inputActionCombo(std::string& value, std::span<const InputAction> actions)
{
    bool changed = false;
    const auto pick = [&](const std::string& name, const std::string& label) {
        if (ImGui::Selectable(label.c_str(), name == value)) {
            value = name;
            changed = true;
        }
    };
    const std::string none = tr("editor.inspector.none");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##value", value.empty() ? none.c_str() : value.c_str())) {
        pick({}, none);
        for (const InputAction& action : actions) {
            pick(action.name, action.name);
        }
        ImGui::EndCombo();
    }

    return changed;
}

bool audioBusCombo(std::string& value, std::span<const AudioBus> buses)
{
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##value", value.c_str())) {
        for (const AudioBus& bus : buses) {
            if (ImGui::Selectable(bus.name.c_str(), bus.name == value)) {
                value = bus.name;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    return changed;
}

bool navigationAreaCombo(std::string& value, std::span<const NavigationArea> areas)
{
    bool changed = false;
    const std::string shown = value.empty() ? std::string(kWalkableAreaName) : value;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##value", shown.c_str())) {
        for (const NavigationArea& area : areas) {
            if (ImGui::Selectable(area.name.c_str(), area.name == shown)) {
                // Walkable хранится пустой строкой: так и без настроек.
                value = area.name == kWalkableAreaName ? std::string() : area.name;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    return changed;
}

bool factionCombo(std::string& value, std::span<const std::string> factions)
{
    bool changed = false;
    const std::string none = tr("editor.inspector.none");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##value", value.empty() ? none.c_str() : value.c_str())) {
        if (ImGui::Selectable(none.c_str(), value.empty())) {
            value.clear();
            changed = true;
        }
        for (const std::string& faction : factions) {
            if (ImGui::Selectable(faction.c_str(), faction == value)) {
                value = faction;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    return changed;
}

bool inputActionGroupField(std::string& value, std::span<const InputAction> actions)
{
    const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
    ImGui::SetNextItemWidth(-(ImGui::GetFrameHeight() + spacing));
    bool changed = ImGui::InputTextWithHint("##value", tr("editor.inspector.none").c_str(), &value);
    ImGui::SameLine(0.0f, spacing);
    if (ImGui::BeginCombo("##groups", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {
        for (const std::string& group : inputActionGroups(actions)) {
            if (ImGui::Selectable(group.c_str(), group == value)) {
                value = group;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    return changed;
}

bool projectFolderField(std::string& value, const ResourceDatabase* resources)
{
    const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
    ImGui::SetNextItemWidth(resources ? -(ImGui::GetFrameHeight() + spacing) : -FLT_MIN);
    bool changed = ImGui::InputText("##value", &value);
    if (!resources) {
        return changed;
    }
    ImGui::SameLine(0.0f, spacing);
    if (ImGui::BeginCombo("##folders", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {
        for (const std::string& folder : resourceFolders(*resources)) {
            if (ImGui::Selectable(folder.c_str(), folder == value)) {
                value = folder;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    return changed;
}

bool componentTypeCombo(std::string& value, const TypeRegistry& registry)
{
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##value", value.empty() ? tr("editor.inspector.none").c_str() : value.c_str())) {
        for (const auto& type : registry.types()) {
            if (type->kind() != TypeKind::Component || type->phases() == 0) {
                continue;
            }
            if (ImGui::Selectable(type->name().c_str(), type->name() == value)) {
                value = type->name();
                changed = true;
            }
            ImGui::SetItemTooltip("%s", tr(type->descriptionKey()).c_str());
        }
        ImGui::EndCombo();
    }

    return changed;
}

} // namespace yqlora::editor
