// Стрельба игрока в тире: кнопка action (Fire) - выстрел из главной камеры
// в точку прицела на range метров. В точке попадания остаётся след пули из
// пула декалей (материал hole): он едет вместе с тем, во что попали (ящик),
// повёрнут каждый раз по-другому и гаснет через holeSeconds. Тело, в
// которое попали, получает толчок impulse, в точке - вспышка частиц sparks.

#include <yqlora/input/Input.hpp>
#include <yqlora/math/Math.hpp>
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/DecalSystem.hpp>
#include <yqlora/render/RenderSystem.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <string>

namespace {

constexpr int kImpactParticles = 12;
// Шаг поворота следов, градусы: золотой угол - соседние следы не повторяются.
constexpr float kHoleTurnStep = 137.5f;

class PlayerGun : public yqlora::Script {
public:
    YQLORA_SCRIPT(PlayerGun)

    std::string action = "Fire";
    yqlora::Ref<yqlora::MaterialAsset> hole;
    float holeSize = 0.15f;
    float holeSeconds = 40.0f;
    float range = 60.0f;
    float impulse = 4.0f;
    float cooldown = 0.15f;
    yqlora::NodeRef sparks;

    YQLORA_FIELDS(
        field("action", &PlayerGun::action, PropertyHint::InputActionName).tooltip("The input action of a shot"),
        field("hole", &PlayerGun::hole).tooltip("Decal material of a bullet hole"),
        field("holeSize", &PlayerGun::holeSize).min(0.01f).tooltip("Side of a bullet hole, m"),
        field("holeSeconds", &PlayerGun::holeSeconds)
            .min(0.0f)
            .tooltip("How long a hole stays, s (0 - until pushed out)"),
        field("range", &PlayerGun::range).min(1.0f).tooltip("How far a shot reaches, m"),
        field("impulse", &PlayerGun::impulse).min(0.0f).tooltip("Push of a shot on the body it hits, N*s"),
        field("cooldown", &PlayerGun::cooldown).min(0.0f).tooltip("Seconds between shots"),
        field("sparks", &PlayerGun::sparks).tooltip("Particle emitter fired where a shot lands")
    )

    // Выстрелить сейчас (как кнопка); false - ещё не время или камеры нет.
    bool shoot()
    {
        const auto* render = scene().system<yqlora::RenderSystem>();
        const yqlora::Camera3D* eye = render ? render->mainCamera() : nullptr;
        if (m_untilReady > 0.0f || !eye) {
            return false;
        }
        m_untilReady = cooldown;
        const yqlora::Vec3 forward = eye->worldForward();
        const auto hit = physics().raycast(eye->worldPosition(), forward, range, {.ignore = {node().id()}});
        if (!hit) {
            return true;
        }
        auto* struck = dynamic_cast<yqlora::Node3D*>(scene().find(hit->node));
        decals().spawn(
            hole,
            hit->point,
            hit->normal,
            yqlora::Vec3(holeSize),
            holeSeconds,
            {.angleDegrees = m_turn, .attachTo = struck}
        );
        m_turn = yqlora::math::wrapDegrees(m_turn + kHoleTurnStep);
        if (auto* body = struck ? struck->getComponent<yqlora::RigidBody>() : nullptr) {
            body->addForceAtPoint(forward * impulse, hit->point, yqlora::ForceMode::Impulse);
        }
        auto* flash = dynamic_cast<yqlora::Node3D*>(scene().find(sparks));
        if (auto* emitter = flash ? flash->getComponent<yqlora::ParticleEmitter>() : nullptr) {
            flash->setWorldPosition(hit->point);
            emitter->emit(kImpactParticles);
        }

        return true;
    }

protected:
    void onUpdate(float deltaSeconds) override
    {
        m_untilReady -= deltaSeconds;
        if (input().wasActionPressed(action)) {
            shoot();
        }
    }

private:
    float m_untilReady = 0.0f;
    float m_turn = 0.0f;
};

} // namespace

YQLORA_REGISTER_SCRIPT(PlayerGun).method("shoot", &PlayerGun::shoot);
