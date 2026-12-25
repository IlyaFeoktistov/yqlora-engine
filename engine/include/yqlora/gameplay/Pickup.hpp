#pragma once

#include "yqlora/gameplay/TriggerWatch.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <string>
#include <utility>

namespace yqlora {

inline constexpr std::string_view kDefaultPickerGroup = "player";

// Подбираемый предмет: монетка, яйцо, патроны, урожай. Узел из группы
// pickerGroup, вошедший в триггеры этого узла, подбирает его: событие
// onPicked с подобравшим, именем предмета item и количеством amount, затем
// узел предмета уходит из сцены (destroyOnPick). Что подбор даёт - счёт,
// здоровье, место в рюкзаке - решает игра по событию: один метод
// рюкзака обслуживает все предметы, они различаются полями.
class YQLORA_API Pickup final : public Component {
public:
    YQLORA_TYPE(Pickup, Component)

    // Группа узлов, которые подбирают (Node::groups); пусто - любой узел.
    const std::string& pickerGroup() const
    {
        return m_pickerGroup;
    }

    void setPickerGroup(std::string group)
    {
        m_pickerGroup = std::move(group);
    }

    // Что это за предмет для игры: "coin", "egg", "ammo".
    const std::string& item() const
    {
        return m_item;
    }

    void setItem(std::string item)
    {
        m_item = std::move(item);
    }

    int amount() const
    {
        return m_amount;
    }

    void setAmount(int amount);

    bool destroyOnPick() const
    {
        return m_destroyOnPick;
    }

    void setDestroyOnPick(bool destroy)
    {
        m_destroyOnPick = destroy;
    }

    bool isPicked() const
    {
        return m_picked;
    }

    // Кто подобрал, что и сколько.
    Event<NodeRef, std::string, int> onPicked;

protected:
    void onStart() override;
    void onEnable() override;
    void onDisable() override;

private:
    std::string m_pickerGroup = std::string(kDefaultPickerGroup);
    std::string m_item;
    int m_amount = 1;
    bool m_destroyOnPick = true;
    bool m_picked = false;
    TriggerWatch m_watch;
};

} // namespace yqlora
