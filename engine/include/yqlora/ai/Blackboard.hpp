#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace yqlora {

// Доска агента: именованные значения, которые читают и пишут узлы дерева и
// скрипты. Ключи и их типы объявлены деревом (BehaviorTreeData::keys):
// значение другого типа или под необъявленным ключом не записывается.
class YQLORA_API Blackboard {
public:
    // Объявить ключ с типом и начальным значением (оно же задаёт тип).
    void declare(std::string name, PropertyValue value);
    bool has(std::string_view name) const;

    // nullopt - ключа нет.
    std::optional<PropertyValue> get(std::string_view name) const;
    // false - ключ не объявлен или значение не того типа.
    bool set(std::string_view name, const PropertyValue& value);

    // Значение ключа типа T; fallback - ключа нет или тип другой.
    template <typename T>
    T value(std::string_view name, T fallback = T{}) const
    {
        const auto found = m_values.find(name);
        if (found == m_values.end()) {
            return fallback;
        }
        const T* typed = std::get_if<T>(&found->second);

        return typed ? *typed : fallback;
    }

    // Все значения - к объявленным начальным.
    void reset();
    // Забыть все ключи: дерево сменилось.
    void clear();

    // Ключи и значения по имени (для отладки и инспектора).
    const std::map<std::string, PropertyValue, std::less<>>& values() const
    {
        return m_values;
    }

private:
    std::map<std::string, PropertyValue, std::less<>> m_values;
    std::map<std::string, PropertyValue, std::less<>> m_initial;
};

} // namespace yqlora
