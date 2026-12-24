#include "yqlora/input/Input.hpp"

#include <algorithm>
#include <span>

namespace yqlora {

namespace {

std::size_t index(Key key)
{
    return static_cast<std::size_t>(key);
}

std::size_t index(MouseButton button)
{
    return static_cast<std::size_t>(button);
}

std::size_t index(GamepadButton button)
{
    return static_cast<std::size_t>(button);
}

bool any(std::span<const bool> flags)
{
    return std::ranges::any_of(flags, [](bool flag) {
        return flag;
    });
}

} // namespace

bool Input::isKeyDown(Key key) const
{
    return m_keysDown[index(key)] && !m_keysTaken[index(key)];
}

bool Input::wasKeyPressed(Key key) const
{
    return m_keysPressed[index(key)] && !m_keysTaken[index(key)];
}

bool Input::wasKeyReleased(Key key) const
{
    return m_keysReleased[index(key)] && !m_keysTaken[index(key)];
}

bool Input::wasKeyTyped(Key key) const
{
    return (m_keysPressed[index(key)] || m_keysRepeated[index(key)]) && !m_keysTaken[index(key)];
}

bool Input::isMouseButtonDown(MouseButton button) const
{
    return m_buttonsDown[index(button)] && !m_buttonsTaken[index(button)];
}

bool Input::wasMouseButtonPressed(MouseButton button) const
{
    return m_buttonsPressed[index(button)] && !m_buttonsTaken[index(button)];
}

bool Input::wasAnythingPressed() const
{
    const auto pressed = [](std::span<const bool> state, std::span<const bool> taken) {
        for (std::size_t i = 0; i < state.size(); ++i) {
            if (state[i] && !taken[i]) {
                return true;
            }
        }

        return false;
    };

    return pressed(m_keysPressed, m_keysTaken) || pressed(m_buttonsPressed, m_buttonsTaken)
           || pressed(m_gamepadPressed, m_gamepadTaken);
}

bool Input::wasMouseButtonReleased(MouseButton button) const
{
    return m_buttonsReleased[index(button)] && !m_buttonsTaken[index(button)];
}

const std::string& Input::text() const
{
    static const std::string kNone;

    return m_textTaken ? kNone : m_text;
}

bool Input::consumedByUi() const
{
    return m_wheelTaken || m_textTaken || any(m_keysTaken) || any(m_buttonsTaken) || any(m_gamepadTaken);
}

Vec2 Input::mousePosition() const
{
    return m_mousePosition;
}

Vec2 Input::mouseDelta() const
{
    return m_mouseDelta;
}

float Input::wheelDelta() const
{
    return m_wheelTaken ? 0.0f : m_wheelDelta;
}

bool Input::isGamepadButtonDown(GamepadButton button) const
{
    return m_gamepadDown[index(button)] && !m_gamepadTaken[index(button)];
}

bool Input::wasGamepadButtonPressed(GamepadButton button) const
{
    return m_gamepadPressed[index(button)] && !m_gamepadTaken[index(button)];
}

bool Input::wasGamepadButtonReleased(GamepadButton button) const
{
    return m_gamepadReleased[index(button)] && !m_gamepadTaken[index(button)];
}

float Input::gamepadAxis(GamepadAxis axis) const
{
    return m_gamepadAxes[static_cast<std::size_t>(axis)];
}

bool Input::isActionDown(std::string_view action) const
{
    const ActionState* state = findAction(action);

    return state && state->down;
}

bool Input::wasActionPressed(std::string_view action) const
{
    const ActionState* state = findAction(action);

    return state && state->pressed;
}

bool Input::wasActionReleased(std::string_view action) const
{
    const ActionState* state = findAction(action);

    return state && state->released;
}

float Input::actionValue(std::string_view action) const
{
    const ActionState* state = findAction(action);

    return state ? state->value : 0.0f;
}

float Input::actionRate(std::string_view action) const
{
    const ActionState* state = findAction(action);

    return state ? state->rate : 0.0f;
}

float Input::actionDelta(std::string_view action) const
{
    const ActionState* state = findAction(action);

    return state ? state->delta : 0.0f;
}

bool Input::isActionMuted(std::string_view action) const
{
    const ActionState* state = findAction(action);

    return state && state->muted;
}

bool Input::isGroupActive(std::string_view group) const
{
    return m_allGroupsActive || group.empty() || m_activeGroups.contains(group);
}

float actionChange(const Input& input, std::string_view action, float perUnit, float perSecond, float deltaSeconds)
{
    return input.actionDelta(action) * perUnit + input.actionRate(action) * perSecond * deltaSeconds;
}

const Input::ActionState* Input::findAction(std::string_view action) const
{
    const auto it = m_actions.find(action);

    return it != m_actions.end() ? &it->second : nullptr;
}

} // namespace yqlora
