#include "yqlora/input/InputBindings.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/input/InputControl.hpp"
#include "yqlora/platform/InputFeeder.hpp"
#include "yqlora/project/Project.hpp"

#include <algorithm>
#include <variant>

namespace yqlora {

namespace {

// Привязка действия с выбором игрока поверх проекта.
void applyChoices(InputAction& action, const std::map<std::size_t, std::string>& chosen)
{
    for (const auto& [index, control] : chosen) {
        if (index < action.bindings.size()) {
            action.bindings[index].control = control;
        } else {
            action.bindings.push_back({.control = control});
        }
    }
}

// Отнять нажатие элемента у игры этого кадра.
void takeControl(InputFeeder& feeder, const InputControl& control)
{
    std::visit(
        [&](auto value) {
            using T = decltype(value);
            if constexpr (
                std::is_same_v<T, Key> || std::is_same_v<T, MouseButton> || std::is_same_v<T, GamepadButton>
            ) {
                feeder.take(value);
            }
        },
        control
    );
}

} // namespace

InputBindings::InputBindings(const EngineServices& services)
    : m_services(services)
{
}

const InputSettings& InputBindings::actions() const
{
    const InputSettings& project = inputSettingsOf(m_services);
    const Project* owner = m_services.project();
    const std::uint64_t settingsRevision = owner ? owner->settings().revision() : 0;
    if (m_actionsRevision != m_revision || m_actionsProject != owner || m_actionsSettingsRevision != settingsRevision) {
        m_actions.actions = project.actions;
        for (InputAction& action : m_actions.actions) {
            if (const auto chosen = m_choices.find(action.name); chosen != m_choices.end()) {
                applyChoices(action, chosen->second);
            }
        }
        m_actionsRevision = m_revision;
        m_actionsProject = owner;
        m_actionsSettingsRevision = settingsRevision;
    }

    return m_actions;
}

const InputAction* InputBindings::findAction(std::string_view action) const
{
    const auto& list = actions().actions;
    const auto found = std::ranges::find(list, action, &InputAction::name);

    return found != list.end() ? &*found : nullptr;
}

std::vector<InputBinding> InputBindings::bindings(std::string_view action) const
{
    const InputAction* found = findAction(action);

    return found ? found->bindings : std::vector<InputBinding>{};
}

bool InputBindings::rebind(std::string_view action, std::size_t index)
{
    const InputAction* found = findAction(action);
    if (!found || index > found->bindings.size()) {
        return false;
    }
    // Род - по элементу проекта: снятая игроком привязка ждёт того же рода.
    m_waitGamepad.reset();
    const auto& project = inputSettingsOf(m_services).actions;
    const auto original = std::ranges::find(project, action, &InputAction::name);
    if (original != project.end() && index < original->bindings.size()) {
        if (const auto control = controlFromName(original->bindings[index].control)) {
            m_waitGamepad = isGamepadControl(*control);
        }
    }
    m_result =
        {.status = RebindStatus::Waiting, .action = std::string(action), .index = index, .control = {}, .conflict = {}};

    return true;
}

void InputBindings::cancel()
{
    if (waiting()) {
        m_result.status = RebindStatus::Cancelled;
    }
}

void InputBindings::update(InputFeeder& feeder)
{
    const Input& input = feeder.input();
    if (m_holding) {
        if (controlValue(input, *m_holding) != 0.0f) {
            takeControl(feeder, *m_holding);
        } else {
            m_holding.reset();
        }
    }
    if (!waiting()) {
        return;
    }
    if (input.wasKeyPressed(Key::Escape)) {
        feeder.take(Key::Escape);
        m_result.status = RebindStatus::Cancelled;

        return;
    }
    for (const InputControl& control : allInputControls()) {
        if (!wasControlActivated(input, control)) {
            continue;
        }
        if (m_waitGamepad && isGamepadControl(control) != *m_waitGamepad) {
            continue;
        }
        takeControl(feeder, control);
        m_holding = control;
        const std::string name(controlName(control));
        m_result.control = name;
        const InputAction* self = findAction(m_result.action);
        const auto& list = actions().actions;
        const auto taken = std::ranges::find_if(list, [&](const InputAction& other) {
            return &other != self && self && other.group == self->group
                   && std::ranges::find(other.bindings, name, &InputBinding::control) != other.bindings.end();
        });
        if (taken != list.end()) {
            m_result.status = RebindStatus::Refused;
            m_result.conflict = taken->name;

            return;
        }
        m_choices[m_result.action][m_result.index] = name;
        m_result.status = RebindStatus::Bound;
        changed();

        return;
    }
}

bool InputBindings::clear(std::string_view action, std::size_t index)
{
    const InputAction* found = findAction(action);
    if (!found || index >= found->bindings.size()) {
        return false;
    }
    m_choices[std::string(action)][index].clear();
    changed();

    return true;
}

void InputBindings::reset(std::string_view action)
{
    if (const auto found = m_choices.find(action); found != m_choices.end()) {
        m_choices.erase(found);
        changed();
    }
}

void InputBindings::resetAll()
{
    m_choices.clear();
    changed();
}

void InputBindings::setChoices(Choices choices)
{
    m_choices = std::move(choices);
    changed();
}

void InputBindings::changed()
{
    ++m_revision;
}

} // namespace yqlora
