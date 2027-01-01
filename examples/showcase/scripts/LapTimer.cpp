// Время круга: машина, въехавшая в триггеры узла (линия старта) по ходу -
// вдоль оси узла вперёд, - начинает круг, а следующий въезд показывает
// время круга и лучшее.

#include "ShowcaseHud.hpp"

#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/i18n/Translate.hpp>
#include <yqlora/physics/Vehicle.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <map>

namespace {

constexpr float kLapHintSeconds = 5.0f;
// Короче этого круг не засчитывается: машина потопталась у линии.
constexpr float kMinLapSeconds = 5.0f;

class LapTimer : public yqlora::Script {
public:
    YQLORA_SCRIPT(LapTimer)

    // Последний круг и лучший, с; пока круга не было - 0.
    float lastLap() const
    {
        return m_last;
    }

    float bestLap() const
    {
        return m_best;
    }

protected:
    void onEnable() override
    {
        m_watch.start(*this, [this](yqlora::NodeRef other) {
            crossed(other);
        });
    }

    void onDisable() override
    {
        m_watch.stop();
    }

    void onUpdate(float deltaSeconds) override
    {
        m_clock += deltaSeconds;
    }

private:
    void crossed(yqlora::NodeRef other)
    {
        auto* car = dynamic_cast<yqlora::Node3D*>(scene().find(other));
        const auto* line = dynamic_cast<const yqlora::Node3D*>(&node());
        const auto* vehicle = car ? car->getComponent<yqlora::Vehicle>() : nullptr;
        if (!vehicle || !line) {
            return;
        }
        // Только по ходу трассы: машина едет вдоль оси линии вперёд.
        const float along = glm::dot(car->worldForward(), line->worldForward()) * vehicle->speed();
        if (along <= 0.0f) {
            return;
        }
        const auto started = m_starts.find(other.id);
        if (started != m_starts.end()) {
            const float lap = m_clock - started->second;
            if (lap < kMinLapSeconds) {
                return;
            }
            m_last = lap;
            m_best = m_best > 0.0f ? std::min(m_best, lap) : lap;
            if (ShowcaseHud* hud = ShowcaseHud::of(scene())) {
                hud->showHint(yqlora::trFormat("showcase.lap", m_last, m_best), kLapHintSeconds);
            }
        } else if (ShowcaseHud* hud = ShowcaseHud::of(scene())) {
            hud->showHint("showcase.lapStart", kLapHintSeconds);
        }
        m_starts[other.id] = m_clock;
    }

    yqlora::TriggerWatch m_watch;
    // Когда каждая машина (по узлу) начала круг, по часам m_clock.
    std::map<yqlora::NodeId, float> m_starts;
    float m_clock = 0.0f;
    float m_last = 0.0f;
    float m_best = 0.0f;
};

YQLORA_REGISTER_SCRIPT(LapTimer)
    .requiresNode<yqlora::Node3D>()
    .method("lastLap", &LapTimer::lastLap)
    .method("bestLap", &LapTimer::bestLap);

} // namespace
