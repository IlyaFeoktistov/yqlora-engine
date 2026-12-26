#pragma once

#include "yqlora/ai/BehaviorNode.hpp"
#include "yqlora/ai/BehaviorTree.hpp"
#include "yqlora/ai/Blackboard.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <cstdint>
#include <memory>

namespace yqlora {

inline constexpr float kDefaultBehaviorTickRate = 10.0f;
inline constexpr float kMinBehaviorTickRate = 1.0f;
inline constexpr float kMaxBehaviorTickRate = 60.0f;

// Выполняет дерево поведения tree на своём узле: решения - tickRate раз в
// секунду (тики агентов разнесены по кадрам), а действия, которые двигают,
// делают это каждый кадр сами. У каждого агента своё дерево узлов и своя
// доска; дерево строится из файла при первом обращении и заново, когда
// файл или типы узлов меняются (BehaviorSystem).
class YQLORA_API BehaviorAgent final : public Component {
public:
    YQLORA_TYPE(BehaviorAgent, Component)

    Ref<BehaviorTreeData> tree;
    float tickRate = kDefaultBehaviorTickRate;
    // Закончившееся дерево начинается заново; иначе стоит до restart().
    bool loop = true;

    // Доска агента с ключами дерева (дерево строится, если ещё не построено).
    Blackboard& blackboard();
    const Blackboard& blackboard() const
    {
        return m_blackboard;
    }

    // Дерево с начала, доска - к начальным значениям.
    void restart();

    void setPaused(bool paused);

    bool paused() const
    {
        return m_paused;
    }

    // Корень дерева узлов; nullptr - дерева нет или файл не построился.
    const BehaviorNode* root() const
    {
        return m_root.get();
    }

    // Самый глубокий выполняющийся узел; nullptr - дерево ничего не делает.
    const BehaviorNode* runningNode() const
    {
        return m_root ? m_root->runningLeaf() : nullptr;
    }

    // Дерево закончилось: true - удачей.
    Event<bool> onTreeFinished;

protected:
    void onEnable() override;
    void onDisable() override;

private:
    friend class BehaviorSystem;

    std::unique_ptr<BehaviorNode> m_root;
    Blackboard m_blackboard;
    // Из чего построено дерево: файл, его ревизия в кэше и ревизия реестра типов.
    ResourceId m_builtTree = 0;
    std::uint64_t m_builtRevision = 0;
    std::uint64_t m_builtTypes = 0;
    bool m_built = false;
    // Секунды с прошлого тика и сколько дерево уже работает.
    float m_sinceTick = 0.0f;
    double m_time = 0.0;
    bool m_paused = false;
    bool m_finished = false;
};

} // namespace yqlora
