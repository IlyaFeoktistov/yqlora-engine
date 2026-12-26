// Скрытность игрока: шаги шумят (бег громче ходьбы, на корточках тихо), а
// присевшего за низким укрытием не видно - точка, куда смотрят глаза
// стражников, опускается.

#include <yqlora/ai/AiWorld.hpp>
#include <yqlora/ai/Perceivable.hpp>
#include <yqlora/gameplay/PlayerController.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <glm/geometric.hpp>

namespace {

// Медленнее этого игрок стоит: шагов нет.
constexpr float kStillSpeed = 0.5f;

class Sneak : public yqlora::Script {
public:
    YQLORA_SCRIPT(Sneak)

    float walkLoudness = 4.0f;
    float runLoudness = 11.0f;
    float stepSeconds = 0.4f;
    float standingAim = 1.2f;
    float crouchingAim = 0.45f;

    YQLORA_FIELDS(
        field("walkLoudness", &Sneak::walkLoudness).min(0.0f).tooltip("How far a walking step is heard, m"),
        field("runLoudness", &Sneak::runLoudness).min(0.0f).tooltip("How far a running step is heard, m"),
        field("stepSeconds", &Sneak::stepSeconds).min(0.05f).tooltip("Seconds between steps"),
        field("standingAim", &Sneak::standingAim).min(0.0f).tooltip("Height eyes look at while standing, m"),
        field("crouchingAim", &Sneak::crouchingAim).min(0.0f).tooltip("Height eyes look at while crouching, m")
    )

protected:
    void onUpdate(float deltaSeconds) override
    {
        auto* walker = node().getComponent<yqlora::PlayerController>();
        if (!walker) {
            return;
        }
        const bool crouching = walker->isCrouching();
        if (auto* body = node().getComponent<yqlora::Perceivable>()) {
            body->aimOffset.y = crouching ? crouchingAim : standingAim;
        }
        const yqlora::Vec3 velocity = walker->velocity();
        const float speed = glm::length(yqlora::Vec3(velocity.x, 0.0f, velocity.z));
        if (speed < kStillSpeed || crouching || walker->isAirborne()) {
            m_sinceStep = 0.0f;

            return;
        }
        m_sinceStep += deltaSeconds;
        if (m_sinceStep >= stepSeconds) {
            m_sinceStep = 0.0f;
            const float loudness = walker->isSprinting() ? runLoudness : walkLoudness;
            ai().noise(node3D().worldPosition(), loudness, {node().id()});
        }
    }

private:
    float m_sinceStep = 0.0f;
};

} // namespace

YQLORA_REGISTER_SCRIPT(Sneak).requiresComponent<yqlora::PlayerController>();
