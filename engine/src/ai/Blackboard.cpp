#include "yqlora/ai/Blackboard.hpp"

namespace yqlora {

void Blackboard::declare(std::string name, PropertyValue value)
{
    m_initial[name] = value;
    m_values[std::move(name)] = std::move(value);
}

bool Blackboard::has(std::string_view name) const
{
    return m_values.contains(name);
}

std::optional<PropertyValue> Blackboard::get(std::string_view name) const
{
    const auto found = m_values.find(name);

    return found == m_values.end() ? std::nullopt : std::optional<PropertyValue>(found->second);
}

bool Blackboard::set(std::string_view name, const PropertyValue& value)
{
    const auto found = m_values.find(name);
    if (found == m_values.end() || found->second.index() != value.index()) {
        return false;
    }
    found->second = value;

    return true;
}

void Blackboard::reset()
{
    m_values = m_initial;
}

void Blackboard::clear()
{
    m_values.clear();
    m_initial.clear();
}

} // namespace yqlora
