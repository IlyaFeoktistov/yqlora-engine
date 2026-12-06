#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Event.hpp"

#include <functional>
#include <map>
#include <vector>

namespace yqlora {

class Component;

// Кто сейчас в триггерах узла компонента-зоны (DamageZone, KillZone,
// Checkpoint, своя зона игры): подписка на onTriggerEnter и onTriggerExit
// всех коллайдеров-триггеров узла. Узел, вошедший через несколько
// триггеров, входит один раз и выходит с последнего.
class YQLORA_API TriggerWatch {
public:
    using Listener = std::function<void(NodeRef)>;

    // Триггеры узла owner на момент вызова; onEnter может быть пустым. Узел
    // без коллайдера-триггера - предупреждение в лог: зона ничего не увидит.
    void start(Component& owner, Listener onEnter);
    void stop();

    // Узлы внутри, по порядку входа.
    std::vector<NodeRef> inside() const;

private:
    std::vector<Connection> m_connections;
    std::map<NodeId, int> m_counts;
    std::vector<NodeRef> m_order;
};

} // namespace yqlora
