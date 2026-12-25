// Свет огня: яркость неровно дрожит, а сам свет чуть гуляет около своего
// места, поэтому тени от предметов шевелятся. Стоит на узле света; дрожь -
// сумма синусов несоизмеримых частот, у каждого огня свой сдвиг по узлу.

#include <yqlora/render/Light3D.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <cmath>
#include <optional>

namespace {

constexpr float kDefaultIntensityShare = 0.25f;
constexpr float kDefaultWander = 0.06f;
constexpr float kDefaultSpeed = 1.0f;
// Частоты дрожи, Гц: несоизмеримые, чтобы рисунок не повторялся на глаз.
constexpr float kSlow = 1.7f;
constexpr float kMiddle = 4.3f;
constexpr float kFast = 9.1f;
constexpr float kTwoPi = 6.2831853f;
// Сдвиг фазы на единицу номера узла: соседние огни дрожат не в такт.
constexpr float kPhasePerId = 0.618f;

class Flicker : public yqlora::Script {
public:
    YQLORA_SCRIPT(Flicker)

    float intensityShare = kDefaultIntensityShare;
    float wander = kDefaultWander;
    float speed = kDefaultSpeed;

    YQLORA_FIELDS(
        field("intensityShare", &Flicker::intensityShare).range(0.0f, 1.0f).tooltip("How much the brightness swings"),
        field("wander", &Flicker::wander).range(0.0f, 1.0f).tooltip("How far the light wanders, m"),
        field("speed", &Flicker::speed).range(0.1f, 5.0f).tooltip("How fast it flickers")
    )

protected:
    void onStart() override
    {
        if (auto* light = dynamic_cast<yqlora::Light3D*>(&node())) {
            m_intensity = light->intensity();
        }
        m_home = node3D().transform().position();
        m_phase = static_cast<float>(node().id() % 1000) * kPhasePerId;
    }

    void onUpdate(float deltaSeconds) override
    {
        m_time += deltaSeconds * speed;
        const float t = m_time + m_phase;
        const auto wave = [&](float hertz, float shift) {
            return std::sin(kTwoPi * hertz * t + shift);
        };
        // От -1 до 1, медленная волна сильнее быстрых.
        const float flicker = 0.55f * wave(kSlow, 0.0f) + 0.3f * wave(kMiddle, 1.3f) + 0.15f * wave(kFast, 2.1f);
        if (auto* light = dynamic_cast<yqlora::Light3D*>(&node()); light && m_intensity) {
            light->setIntensity(*m_intensity * (1.0f + intensityShare * flicker));
        }
        const yqlora::Vec3 offset{
            wave(kSlow * 0.7f, 0.4f),
            0.5f * wave(kMiddle * 0.6f, 2.7f),
            wave(kSlow * 0.9f, 4.0f)
        };
        node3D().transform().setPosition(m_home + offset * wander);
    }

private:
    std::optional<float> m_intensity;
    yqlora::Vec3 m_home{0.0f};
    float m_phase = 0.0f;
    float m_time = 0.0f;
};

YQLORA_REGISTER_SCRIPT(Flicker).requiresNode<yqlora::Node3D>();

} // namespace
