#include "yqlora/input/InputContexts.hpp"

#include "yqlora/input/Cursor.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/input/InputContext.hpp"
#include "yqlora/input/InputSettings.hpp"

#include <algorithm>
#include <set>
#include <string_view>

namespace yqlora {

void InputContexts::add(InputContext& context)
{
    remove(context);
    m_entries.push_back({.context = &context, .lifetime = context.lifetime(), .order = m_nextOrder++});
}

void InputContexts::remove(const InputContext& context)
{
    std::erase_if(m_entries, [&](const Entry& entry) {
        return entry.context == &context;
    });
}

bool InputContexts::empty() const
{
    return std::ranges::none_of(m_entries, [](const Entry& entry) {
        return !entry.lifetime.expired();
    });
}

std::vector<const InputContexts::Entry*> InputContexts::sorted() const
{
    std::vector<const Entry*> entries;
    for (const Entry& entry : m_entries) {
        if (!entry.lifetime.expired()) {
            entries.push_back(&entry);
        }
    }
    std::ranges::sort(entries, [](const Entry* a, const Entry* b) {
        if (a->context->priority() != b->context->priority()) {
            return a->context->priority() > b->context->priority();
        }

        return a->order > b->order;
    });

    return entries;
}

void InputContexts::apply(Input& input, Cursor& cursor, const InputSettings& settings)
{
    std::erase_if(m_entries, [](const Entry& entry) {
        return entry.lifetime.expired();
    });
    const std::vector<const Entry*> stack = sorted();
    input.m_allGroupsActive = stack.empty();
    input.m_activeGroups.clear();
    cursor.m_mode = CursorMode::Visible;
    if (!stack.empty()) {
        const InputContext& top = *stack.front()->context;
        const std::string& hold = top.cursorHoldAction();
        // Читается до заглушения: держать курсор нужно самому контексту.
        const bool held = hold.empty() || input.isActionDown(hold);
        cursor.m_mode = held ? top.cursor() : CursorMode::Visible;
        for (const Entry* entry : stack) {
            input.m_activeGroups.insert(entry->context->groups().begin(), entry->context->groups().end());
            if (entry->context->blockLower()) {
                break;
            }
        }
    }

    std::set<std::string_view> seen;
    for (const InputAction& action : settings.actions) {
        const auto found = input.m_actions.find(action.name);
        // При повторе имени действует первое, как и при подсчёте действий.
        if (found == input.m_actions.end() || !seen.insert(action.name).second) {
            continue;
        }
        Input::ActionState& state = found->second;
        ActionMemory& memory = m_memory[action.name];
        const bool rawDown = state.down;
        state.muted = !input.isGroupActive(action.group);
        const bool isButton = action.kind == InputActionKind::Button;
        if (state.muted) {
            memory.awaitingRelease = isButton && rawDown;
        } else if (!rawDown) {
            memory.awaitingRelease = false;
        }
        if (state.muted || memory.awaitingRelease) {
            state.down = false;
            state.value = 0.0f;
            state.rate = 0.0f;
            state.delta = 0.0f;
        }
        state.pressed = state.down && !memory.wasDown;
        state.released = !state.down && memory.wasDown;
        memory.wasDown = state.down;
    }
}

} // namespace yqlora
