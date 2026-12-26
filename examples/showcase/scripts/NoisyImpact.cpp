// Шум удара: тело, ударившееся сильнее minImpulse, шумит на loudness метров.
// Брошенный камень отвлекает стражников: они идут туда, где он упал.

#include <yqlora/ai/AiWorld.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

namespace {

class NoisyImpact : public yqlora::Script {
public:
    YQLORA_SCRIPT(NoisyImpact)

    float loudness = 14.0f;
    float minImpulse = 2.0f;
    float quietSeconds = 0.3f;

    YQLORA_FIELDS(
        field("loudness", &NoisyImpact::loudness).min(0.0f).tooltip("How far the hit is heard, m"),
        field("minImpulse", &NoisyImpact::minImpulse).min(0.0f).tooltip("Softer hits make no noise, N*s"),
        field("quietSeconds", &NoisyImpact::quietSeconds)
            .min(0.0f)
            .tooltip("Seconds of quiet after a noise: bounces do not repeat it")
    )

protected:
    void onStart() override
    {
        auto* body = node().getComponent<yqlora::RigidBody>();
        if (!body) {
            return;
        }
        body->onCollisionEnter
            .connect(
                *this,
                [this](const yqlora::Collision& hit) {
                    if (hit.impulse < minImpulse || m_quiet > 0.0f) {
                        return;
                    }
                    m_quiet = quietSeconds;
                    ai().noise(node3D().worldPosition(), loudness, {node().id()});
                }
            )
            .release();
    }

    void onUpdate(float deltaSeconds) override
    {
        m_quiet -= deltaSeconds;
    }

private:
    float m_quiet = 0.0f;
};

} // namespace

YQLORA_REGISTER_SCRIPT(NoisyImpact).requiresComponent<yqlora::RigidBody>();
