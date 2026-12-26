#include "yqlora/editor/ui/widgets/ChoiceFields.hpp"

#include "yqlora/ai/AiSettings.hpp"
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

namespace {

// Имя из списка names или "нет" (пустая строка).
bool optionalNameCombo(std::string& value, std::span<const std::string> names)
{
    bool changed = false;
    const std::string none = tr("editor.inspector.none");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##value", value.empty() ? none.c_str() : value.c_str())) {
        if (ImGui::Selectable(none.c_str(), value.empty())) {
            value.clear();
            changed = true;
        }
        for (const std::string& name : names) {
            if (ImGui::Selectable(name.c_str(), name == value)) {
                value = name;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    return changed;
}

} // namespace

bool factionCombo(std::string& value, std::span<const std::string> factions)
{
    return optionalNameCombo(value, factions);
}

bool blackboardKeyCombo(std::string& value, std::span<const std::string> keys)
{
    return optionalNameCombo(value, keys);
}

bool factionMatrixField(ListValue& list, std::span<const std::string> factions)
{
    using Rows = PropertyStorage<std::vector<FactionAttitude>>;
    AiSettings settings;
    settings.attitudes = Rows::load(list);
    if (factions.empty()) {
        ImGui::TextDisabled("%s", tr("editor.settings.noFactions").c_str());

        return false;
    }
    const int columns = static_cast<int>(factions.size()) + 1;
    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_HighlightHoveredColumn
                                       | ImGuiTableFlags_BordersInnerV;
    if (!ImGui::BeginTable("attitudes", columns, kFlags)) {
        return false;
    }
    ImGui::TableSetupColumn("##faction", ImGuiTableColumnFlags_NoHide);
    // Столбцы в обратном порядке: каждая пара - одна клетка, таблица - треугольник.
    for (auto it = factions.rbegin(); it != factions.rend(); ++it) {
        ImGui::TableSetupColumn(it->c_str(), ImGuiTableColumnFlags_AngledHeader | ImGuiTableColumnFlags_WidthFixed);
    }
    ImGui::TableAngledHeadersRow();
    bool changed = false;
    const std::span<const std::string_view> names = EnumNames<Attitude>::names;
    for (std::size_t row = 0; row < factions.size(); ++row) {
        ImGui::PushID(static_cast<int>(row));
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(factions[row].c_str());
        for (std::size_t column = factions.size(); column-- > row;) {
            ImGui::TableNextColumn();
            ImGui::PushID(static_cast<int>(column));
            const Attitude current = settings.attitude(factions[row], factions[column]);
            const std::string shown = tr("enum." + std::string(enumName(current)));
            ImGui::SetNextItemWidth(ImGui::CalcTextSize(shown.c_str()).x + ImGui::GetFrameHeight() * 2.0f);
            if (ImGui::BeginCombo("##attitude", shown.c_str(), ImGuiComboFlags_NoArrowButton)) {
                for (std::size_t value = 0; value < names.size(); ++value) {
                    const auto attitude = static_cast<Attitude>(value);
                    if (ImGui::Selectable(tr("enum." + std::string(names[value])).c_str(), attitude == current)) {
                        settings.setAttitude(factions[row], factions[column], attitude);
                        changed = true;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s - %s", factions[row].c_str(), factions[column].c_str());
            ImGui::PopID();
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
    if (changed) {
        list = Rows::store(settings.attitudes);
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
