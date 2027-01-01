// Взрыв ветра: раз в period секунд зона ветра узла дует с силой blastSpeed
// burst секунд, потом стихает до нуля. Стоит на узле с зоной ветра
// (обычно radial): трава вокруг ложится кольцом и поднимается.

#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>
#include <yqlora/wind/WindZone.hpp>

#include <algorithm>
#include <cmath>

namespace {

constexpr float kDefaultPeriod = 5.0f;
constexpr float kDefaultBurst = 1.2f;
constexpr float kDefaultBlastSpeed = 14.0f;
// Доля порыва, за которую сила нарастает: удар резкий, спад плавный.
constexpr float kRiseShare = 0.1f;

class WindPulse : public yqlora::Script {
public:
    YQLORA_SCRIPT(WindPulse)

    float period = kDefaultPeriod;
    float burst = kDefaultBurst;
    float blastSpeed = kDefaultBlastSpeed;

    YQLORA_FIELDS(
        field("period", &WindPulse::period).min(0.1f).tooltip("Seconds between blasts"),
        field("burst", &WindPulse::burst).min(0.05f).tooltip("How long a blast blows, s"),
        field("blastSpeed", &WindPulse::blastSpeed).tooltip("Wind speed at the peak of a blast, m/s")
    )

protected:
    void onStart() override
    {
        m_zone = node().getComponent<yqlora::WindZone>();
    }

    void onUpdate(float deltaSeconds) override
    {
        if (!m_zone) {
            return;
        }
        m_time = std::fmod(m_time + deltaSeconds, std::max(period, burst));
        const float share = m_time / burst;
        float strength = 0.0f;
        if (share < kRiseShare) {
            strength = share / kRiseShare;
        } else if (share < 1.0f) {
            strength = 1.0f - (share - kRiseShare) / (1.0f - kRiseShare);
        }
        m_zone->speed = blastSpeed * strength;
    }

private:
    yqlora::WindZone* m_zone = nullptr;
    float m_time = 0.0f;
};

YQLORA_REGISTER_SCRIPT(WindPulse).requiresNode<yqlora::Node3D>().requiresComponent<yqlora::WindZone>();

} // namespace
