#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <vector>

namespace yqlora {

class BehaviorAgent;

// Тики деревьев поведения агентов сцены. Агент тикает не чаще своего
// tickRate и не больше раза за кадр; первый тик каждого нового агента
// сдвинут на свою долю периода, поэтому сотня агентов не тикает в одном кадре.
class YQLORA_API BehaviorSystem final : public SceneSystem {
public:
    YQLORA_TYPE(BehaviorSystem, SceneSystem)

    explicit BehaviorSystem(Scene& scene);

    void update(float deltaSeconds) override;
    // Деревья агентов строятся заново после загрузки: в них могли быть узлы модуля.
    void beforeModuleUnload(std::string_view module) override;

    void add(BehaviorAgent& agent);
    void remove(BehaviorAgent& agent);

    // Построить дерево агента, если его нет или оно устарело.
    void prepare(BehaviorAgent& agent);

    // Сколько тиков деревьев было в последнем кадре (для отладки и тестов).
    int lastFrameTicks() const
    {
        return m_lastFrameTicks;
    }

private:
    void tickAgent(BehaviorAgent& agent, float deltaSeconds);

    std::vector<BehaviorAgent*> m_agents;
    // Доля периода для первого тика следующего агента.
    float m_nextPhase = 0.0f;
    int m_lastFrameTicks = 0;
};

} // namespace yqlora
