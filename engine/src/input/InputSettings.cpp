#include "yqlora/input/InputSettings.hpp"

#include "yqlora/debug/StatsOverlay.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"

#include <algorithm>
#include <utility>

namespace yqlora {

namespace {

// Сдвиг мыши в точках против отклонения стика от -1 до 1: без множителя
// мышь поворачивала бы обзор во много раз быстрее стика.
constexpr float kMouseLookScale = 0.1f;

InputAction button(std::string name, std::vector<InputBinding> bindings, std::string_view group = kGameplayInputGroup)
{
    return {
        .name = std::move(name),
        .kind = InputActionKind::Button,
        .bindings = std::move(bindings),
        .group = std::string(group),
    };
}

InputAction axis(std::string name, std::vector<InputBinding> bindings, std::string_view group = kGameplayInputGroup)
{
    return {
        .name = std::move(name),
        .kind = InputActionKind::Axis,
        .bindings = std::move(bindings),
        .group = std::string(group),
    };
}

} // namespace

std::vector<InputAction> defaultInputActions()
{
    return {
        axis("MoveX", {{"D", 1.0f}, {"A", -1.0f}, {"Right", 1.0f}, {"Left", -1.0f}, {"GamepadLeftStickX", 1.0f}}),
        axis("MoveY", {{"W", 1.0f}, {"S", -1.0f}, {"Up", 1.0f}, {"Down", -1.0f}, {"GamepadLeftStickY", 1.0f}}),
        axis("LookX", {{"MouseX", kMouseLookScale}, {"GamepadRightStickX", 1.0f}}, kCameraInputGroup),
        axis("LookY", {{"MouseY", kMouseLookScale}, {"GamepadRightStickY", 1.0f}}, kCameraInputGroup),
        axis("Zoom", {{"MouseWheel", 1.0f}, {"GamepadDpadUp", 1.0f}, {"GamepadDpadDown", -1.0f}}, kCameraInputGroup),
        button("Jump", {{"Space"}, {"GamepadSouth"}}),
        button("Sprint", {{"LeftShift"}, {"GamepadLeftStick"}}),
        button("Crouch", {{"LeftCtrl"}, {"C"}, {"GamepadEast"}}),
        button("Fire", {{"MouseLeft"}, {"GamepadRightTrigger"}}),
        button("Aim", {{"MouseRight"}, {"GamepadLeftTrigger"}}),
        button("Interact", {{"E"}, {"GamepadWest"}}),
        axis("Throttle", {{"W", 1.0f}, {"Up", 1.0f}, {"GamepadRightTrigger", 1.0f}}, kVehicleInputGroup),
        axis("Brake", {{"S", 1.0f}, {"Down", 1.0f}, {"GamepadLeftTrigger", 1.0f}}, kVehicleInputGroup),
        axis(
            "Steer",
            {{"D", 1.0f}, {"A", -1.0f}, {"Right", 1.0f}, {"Left", -1.0f}, {"GamepadLeftStickX", 1.0f}},
            kVehicleInputGroup
        ),
        button("Handbrake", {{"Space"}, {"GamepadSouth"}}, kVehicleInputGroup),
        button("Recover", {{"F"}, {"GamepadNorth"}}, kVehicleInputGroup),
        // Без группы: открывает меню паузы и закрывает его, поэтому работает
        // под любым контекстом.
        button("Pause", {{"Escape"}, {"GamepadStart"}}, {}),
        // Оверлей статистики кадра (FrameStats): тоже под любым контекстом.
        button(std::string(kStatisticsAction), {{"F3"}}, {}),
        button(std::string(kUiUpAction), {{"Up"}, {"GamepadDpadUp"}}, kUiInputGroup),
        button(std::string(kUiDownAction), {{"Down"}, {"GamepadDpadDown"}}, kUiInputGroup),
        button(std::string(kUiLeftAction), {{"Left"}, {"GamepadDpadLeft"}}, kUiInputGroup),
        button(std::string(kUiRightAction), {{"Right"}, {"GamepadDpadRight"}}, kUiInputGroup),
        button(std::string(kUiAcceptAction), {{"Enter"}, {"GamepadSouth"}}, kUiInputGroup),
        button(std::string(kUiCancelAction), {{"Escape"}, {"GamepadEast"}}, kUiInputGroup),
    };
}

std::vector<std::string> inputActionGroups(std::span<const InputAction> actions)
{
    std::vector<std::string> groups;
    for (const InputAction& action : actions) {
        if (!action.group.empty()) {
            groups.push_back(action.group);
        }
    }
    std::ranges::sort(groups);
    const auto [first, last] = std::ranges::unique(groups);
    groups.erase(first, last);

    return groups;
}

InputSettings::InputSettings()
    : actions(defaultInputActions())
{
}

const InputSettings& inputSettingsOf(const EngineServices& services)
{
    static const InputSettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<InputSettings>()) : nullptr;

    return section ? static_cast<const InputSettings&>(*section) : defaults;
}

} // namespace yqlora
