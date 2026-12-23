#pragma once

#include "yqlora/reflection/Property.hpp"

#include <functional>
#include <string>
#include <vector>

namespace yqlora {

class Component;
class EventBase;
class Node;

// Параметр события: имя для подписи и тип значения, которым его получают
// Luau, визуальные скрипты и постоянные подписчики.
struct EventParameter {
    std::string name;
    PropertyType type = PropertyType::Bool;
};

// Событие компонента или узла в реестре: .event("onTimeout", &Timer::onTimeout).
struct EventInfo {
    std::string name;
    std::vector<EventParameter> parameters;
    // Само событие у компонента или узла этого типа или наследника: задано
    // то, что подходит виду типа.
    std::function<EventBase&(Component&)> ofComponent;
    std::function<EventBase&(Node&)> ofNode;
};

} // namespace yqlora
