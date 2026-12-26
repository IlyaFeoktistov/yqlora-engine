// Патруль: агент навигации своего узла обходит точки waypoints по кругу,
// постояв в каждой wait секунд. Точку без пути пропускает.

#include <yqlora/navigation/NavigationAgent.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <vector>

namespace {

class Patrol : public yqlora::Script {
public:
    YQLORA_SCRIPT(Patrol)

    std::vector<yqlora::NodeRef> waypoints;
    float wait = 0.5f;

    YQLORA_FIELDS(
        field("waypoints", &Patrol::waypoints).tooltip("Points the character walks between, in turn"),
        field("wait", &Patrol::wait).min(0.0f).tooltip("Seconds the character stands at each point")
    )

protected:
    void onStart() override
    {
        auto* agent = node().getComponent<yqlora::NavigationAgent>();
        if (!agent) {
            return;
        }
        agent->onArrived
            .connect(
                *this,
                [this] {
                    m_waiting = wait;
                }
            )
            .release();
        agent->onNoPath
            .connect(
                *this,
                [this] {
                    m_next = (m_next + 1) % std::max<std::size_t>(waypoints.size(), 1);
                }
            )
            .release();
        m_waiting = 0.0f;
    }

    void onUpdate(float deltaSeconds) override
    {
        auto* agent = node().getComponent<yqlora::NavigationAgent>();
        if (!agent || waypoints.empty() || agent->isMoving()) {
            return;
        }
        m_waiting -= deltaSeconds;
        if (m_waiting > 0.0f) {
            return;
        }
        const auto* point = scene().find<yqlora::Node3D>(waypoints[m_next]);
        m_next = (m_next + 1) % waypoints.size();
        if (point) {
            agent->setDestination(point->worldPosition());
        }
    }

private:
    std::size_t m_next = 0;
    float m_waiting = 0.0f;
};

} // namespace

YQLORA_REGISTER_SCRIPT(Patrol).requiresNode<yqlora::Node3D>();
