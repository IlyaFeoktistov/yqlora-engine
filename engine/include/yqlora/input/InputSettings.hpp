#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class EngineServices;

enum class InputActionKind : std::uint8_t {
    // Нажата, зажата, отпущена.
    Button,
    // Значение от -1 до 1: сумма привязок со своими множителями.
    Axis,
};

// Привязка действия к элементу управления по имени (см. InputControl). У оси
// значение элемента умножается на scale: две клавиши с 1 и -1 - ось, у мыши
// scale - чувствительность.
struct InputBinding {
    std::string control;
    float scale = 1.0f;
};

// Группы стандартных действий (defaultInputActions). Своих групп игра
// заводит сколько угодно: группа - просто имя у действия.
inline constexpr std::string_view kGameplayInputGroup = "Gameplay";
inline constexpr std::string_view kCameraInputGroup = "Camera";

// Действие: скрипты спрашивают его по имени, а не клавишу, поэтому
// переназначение клавиш не трогает код игры.
struct InputAction {
    std::string name;
    InputActionKind kind = InputActionKind::Button;
    std::vector<InputBinding> bindings;
    // Контексты ввода (InputContext) пускают или глушат действия группами.
    // Пусто - действие не глушится никогда. Действие из файла без группы
    // получает Gameplay.
    std::string group = std::string(kGameplayInputGroup);
};

// Раздел Input настроек проекта: действия ввода и их привязки. Новый
// проект начинает со стандартного набора (defaultInputActions); к нему же
// возвращает "Сбросить к стандартному".
class YQLORA_API InputSettings final : public SettingsSection {
public:
    YQLORA_TYPE(InputSettings, SettingsSection)

    InputSettings();

    std::vector<InputAction> actions;
};

// Действия, которые нужны почти любой игре: движение, обзор, прыжок,
// ускорение, присесть, стрельба, прицел, действие, пауза. Каждое привязано
// и к клавиатуре с мышью, и к геймпаду.
YQLORA_API std::vector<InputAction> defaultInputActions();

// Группы действий без повторов и пустых, по алфавиту: из них выбирают в
// инспекторе (PropertyHint::InputActionGroup).
YQLORA_API std::vector<std::string> inputActionGroups(std::span<const InputAction> actions);

// Раздел Input открытого проекта, а без проекта - стандартный набор действий.
YQLORA_API const InputSettings& inputSettingsOf(const EngineServices& services);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::InputActionKind, "Button", "Axis")
YQLORA_RECORD(
    yqlora::InputBinding,
    field("control", &yqlora::InputBinding::control, PropertyHint::InputControlName),
    field("scale", &yqlora::InputBinding::scale)
)

YQLORA_RECORD(
    yqlora::InputAction,
    field("name", &yqlora::InputAction::name),
    field("kind", &yqlora::InputAction::kind),
    field("bindings", &yqlora::InputAction::bindings),
    field("group", &yqlora::InputAction::group, PropertyHint::InputActionGroup)
)
