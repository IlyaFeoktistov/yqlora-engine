#include "yqlora/ai/BehaviorSystem.hpp"

#include "yqlora/ai/BehaviorAgent.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Шаг доли первого тика: золотое сечение раскладывает доли агентов по
// периоду почти равномерно при любом их числе.
constexpr float kPhaseStep = 0.618034f;

float periodOf(const BehaviorAgent& agent)
{
    return 1.0f / std::clamp(agent.tickRate, kMinBehaviorTickRate, kMaxBehaviorTickRate);
}

} // namespace

BehaviorSystem::BehaviorSystem(Scene& scene)
    : SceneSystem(scene)
{
}

void BehaviorSystem::add(BehaviorAgent& agent)
{
    if (std::ranges::find(m_agents, &agent) != m_agents.end()) {
        return;
    }
    m_agents.push_back(&agent);
    agent.m_sinceTick = m_nextPhase * periodOf(agent);
    m_nextPhase = std::fmod(m_nextPhase + kPhaseStep, 1.0f);
}

void BehaviorSystem::remove(BehaviorAgent& agent)
{
    std::erase(m_agents, &agent);
}

void BehaviorSystem::prepare(BehaviorAgent& agent)
{
    const EngineServices& services = scene().services();
    const auto loaded = services.resources().get<BehaviorTreeData>(agent.tree.id);
    const std::uint64_t types = services.registry().revision();
    if (agent.m_built && agent.m_builtTree == agent.tree.id && agent.m_builtRevision == loaded.revision
        && agent.m_builtTypes == types) {
        return;
    }
    agent.m_built = true;
    agent.m_builtTree = agent.tree.id;
    agent.m_builtRevision = loaded.revision;
    agent.m_builtTypes = types;
    agent.m_finished = false;
    agent.m_root.reset();
    agent.m_blackboard.clear();
    if (!loaded.data) {
        return;
    }
    std::string error;
    agent.m_root = buildBehaviorTree(services.registry(), *loaded.data, error);
    if (!agent.m_root) {
        log::error("Behaviour tree of '{}' is not built: {}", agent.owner()->name(), error);

        return;
    }
    declareBlackboardKeys(agent.m_blackboard, *loaded.data);
}

void BehaviorSystem::beforeModuleUnload(std::string_view /*module*/)
{
    // Все агенты сцены, и выключенные: их деревья тоже могли быть построены.
    for (BehaviorAgent* agent : scene().components<BehaviorAgent>()) {
        agent->m_root.reset();
        agent->m_built = false;
    }
}

void BehaviorSystem::update(float deltaSeconds)
{
    m_lastFrameTicks = 0;
    // Копия: тик может включить или выключить агентов.
    const std::vector<BehaviorAgent*> agents = m_agents;
    for (BehaviorAgent* agent : agents) {
        if (std::ranges::find(m_agents, agent) == m_agents.end() || !agent->activeAndEnabled()) {
            continue;
        }
        tickAgent(*agent, deltaSeconds);
    }
}

void BehaviorSystem::tickAgent(BehaviorAgent& agent, float deltaSeconds)
{
    prepare(agent);
    if (!agent.m_root || agent.m_paused || agent.m_finished) {
        return;
    }
    agent.m_sinceTick += deltaSeconds;
    const float period = periodOf(agent);
    if (agent.m_sinceTick < period) {
        BehaviorContext
            frame{*agent.owner(), scene(), agent.m_blackboard, deltaSeconds, agent.m_time + agent.m_sinceTick};
        agent.m_root->frame(frame);

        return;
    }
    const float elapsed = agent.m_sinceTick;
    // Отставание не копится: после долгого кадра - один тик, не очередь.
    agent.m_sinceTick = std::fmod(agent.m_sinceTick, period);
    agent.m_time += elapsed;
    BehaviorContext context{*agent.owner(), scene(), agent.m_blackboard, elapsed, agent.m_time};
    ++m_lastFrameTicks;
    const BehaviorStatus status = agent.m_root->run(context);
    context.finishTick();
    if (status == BehaviorStatus::Running) {
        return;
    }
    agent.m_finished = !agent.loop;
    agent.onTreeFinished.emit(status == BehaviorStatus::Success);
}

} // namespace yqlora
