// Стрельба игрока в тире: пока держат кнопку action (Fire), автомат бьёт
// очередью раз в cooldown секунд из главной камеры на range метров. Пули
// летят в конусе разброса: он растёт с каждым выстрелом очереди и сходится
// обратно, когда не стреляют; каждый выстрел подбрасывает взгляд (отдача:
// вверх и случайно вбок через риг камеры). В точке попадания остаётся след
// пули из пула декалей (материал hole): он едет вместе с тем, во что
// попали (ящик), повёрнут каждый раз по-другому и гаснет через
// holeSeconds. Тело, в которое попали, получает толчок impulse, в точке -
// вспышка частиц sparks.

#include <yqlora/camera/CameraDirector.hpp>
#include <yqlora/camera/LookCamera.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/math/Math.hpp>
#include <yqlora/math/Random.hpp>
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

#include <algorithm>
#include <cmath>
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
    float cooldown = 0.1f;
    bool automatic = true;
    float spreadDegrees = 0.3f;
    float maxSpreadDegrees = 4.0f;
    float spreadPerShot = 0.6f;
    float spreadRecovery = 8.0f;
    float recoilUp = 0.8f;
    float recoilSide = 0.35f;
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
        field("automatic", &PlayerGun::automatic).tooltip("Fire while the button is held, not once per press"),
        field("spreadDegrees", &PlayerGun::spreadDegrees).min(0.0f).tooltip("Spread of the first shot, degrees"),
        field("maxSpreadDegrees", &PlayerGun::maxSpreadDegrees)
            .min(0.0f)
            .tooltip("The widest spread of a long burst, degrees"),
        field("spreadPerShot", &PlayerGun::spreadPerShot)
            .min(0.0f)
            .tooltip("How much each shot widens the spread, degrees"),
        field("spreadRecovery", &PlayerGun::spreadRecovery)
            .min(0.0f)
            .tooltip("How fast the spread closes without shooting, degrees per second"),
        field("recoilUp", &PlayerGun::recoilUp).tooltip("How far a shot throws the view up, degrees"),
        field("recoilSide", &PlayerGun::recoilSide)
            .min(0.0f)
            .tooltip("The largest random throw of the view sideways, degrees"),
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
        // Пуля - в конусе текущего разброса вокруг взгляда.
        const yqlora::Vec2 offset = m_random.insideUnitCircle() * std::tan(glm::radians(m_spread));
        const yqlora::Vec3 forward = glm::normalize(
            eye->worldForward() + eye->worldRight() * offset.x + eye->worldUp() * offset.y
        );
        m_spread = std::min(m_spread + spreadPerShot, std::max(maxSpreadDegrees, spreadDegrees));
        kick();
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
        const bool firing = automatic ? input().isActionDown(action) : input().wasActionPressed(action);
        if (!firing || m_untilReady > 0.0f) {
            m_spread = std::max(m_spread - spreadRecovery * deltaSeconds, spreadDegrees);
        }
        if (firing) {
            shoot();
        }
    }

private:
    // Отдача: взгляд рига, который сейчас ведёт камеру, - вверх и вбок.
    void kick()
    {
        for (const yqlora::CameraDirector* director : scene().components<yqlora::CameraDirector>()) {
            auto* look = dynamic_cast<yqlora::LookCamera*>(scene().find(director->activeRig()));
            if (look) {
                look->addLook(m_random.range(-recoilSide, recoilSide), recoilUp);
            }
        }
    }

    float m_untilReady = 0.0f;
    float m_turn = 0.0f;
    float m_spread = 0.0f;
    yqlora::Random m_random;
};

} // namespace

YQLORA_REGISTER_SCRIPT(PlayerGun).method("shoot", &PlayerGun::shoot);
