// Удар игрока от третьего лица: кнопка action (Fire) - прямой правой
// анимацией punch на слое верхней половины тела; через hitDelay перед грудью
// проходит шар radius на reach метров. Тот, в кого он попал, теряет damage
// здоровья (Health на нём или выше), часть его рэгдолла получает толчок,
// дерево растительности (Foliage) срубается, в точке удара - вспышка частиц
// sparks, а драка шумит на noise метров. С предметом в руках (Carrier)
// удара нет: кнопка бросает предмет.

#include "Carrier.hpp"

#include <yqlora/ai/AiWorld.hpp>
#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/animation/Ragdoll.hpp>
#include <yqlora/foliage/Foliage.hpp>
#include <yqlora/gameplay/Health.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <string>

namespace {

constexpr float kChestHeight = 1.3f;
constexpr float kPunchFade = 0.06f;
constexpr int kImpactParticles = 24;

class PlayerPunch : public yqlora::Script {
public:
    YQLORA_SCRIPT(PlayerPunch)

    std::string action = "Fire";
    yqlora::Ref<yqlora::AnimationData> punch;
    std::string punchLayer = "Punch";
    float reach = 1.1f;
    float radius = 0.25f;
    float damage = 25.0f;
    float impulse = 30.0f;
    float hitDelay = 0.15f;
    float cooldown = 0.45f;
    float noise = 8.0f;
    yqlora::NodeRef sparks;

    YQLORA_FIELDS(
        field("action", &PlayerPunch::action, PropertyHint::InputActionName).tooltip("The input action of a punch"),
        field("punch", &PlayerPunch::punch).tooltip("The punch, played on the upper body"),
        field("punchLayer", &PlayerPunch::punchLayer).tooltip("Animation layer of the upper body"),
        field("reach", &PlayerPunch::reach).min(0.1f).tooltip("How far a punch reaches from the chest, m"),
        field("radius", &PlayerPunch::radius).min(0.01f).tooltip("Radius of the fist for hitting, m"),
        field("damage", &PlayerPunch::damage).min(0.0f).tooltip("Health a punch takes"),
        field("impulse", &PlayerPunch::impulse).min(0.0f).tooltip("Push of a punch on bodies and ragdoll parts, N*s"),
        field("hitDelay", &PlayerPunch::hitDelay).min(0.0f).tooltip("Seconds from the start of a punch to the hit"),
        field("cooldown", &PlayerPunch::cooldown).min(0.0f).tooltip("Seconds between punches"),
        field("noise", &PlayerPunch::noise).min(0.0f).tooltip("How far a fight is heard, m"),
        field("sparks", &PlayerPunch::sparks).tooltip("Particle emitter fired where a punch lands")
    )

    // Ударить сейчас (как кнопка); false - ещё не время или руки заняты.
    bool punchNow()
    {
        const auto* carrier = node().getComponent<Carrier>();
        if (m_untilReady > 0.0f || (carrier && carrier->held().id != 0)) {
            return false;
        }
        if (auto* animation = node().findComponentInChildren<yqlora::AnimationPlayer>()) {
            animation->playLayer(punchLayer, punch, kPunchFade);
        }
        m_untilHit = hitDelay;
        m_untilReady = cooldown;
        const auto* body = node().findComponentInChildren<yqlora::AnimationPlayer>();
        m_layerLeft = body ? body->length(punch) : 0.0f;

        return true;
    }

protected:
    void onUpdate(float deltaSeconds) override
    {
        m_untilReady -= deltaSeconds;
        if (input().wasActionPressed(action)) {
            punchNow();
        }
        if (m_untilHit >= 0.0f) {
            m_untilHit -= deltaSeconds;
            if (m_untilHit < 0.0f) {
                strike();
            }
        }
        // Клип удара зациклен: после одного раза слой снимается.
        if (m_layerLeft > 0.0f) {
            m_layerLeft -= deltaSeconds;
            auto* animation = node().findComponentInChildren<yqlora::AnimationPlayer>();
            if (m_layerLeft <= 0.0f && animation) {
                animation->stopLayer(punchLayer, kPunchFade);
            }
        }
    }

private:
    void strike()
    {
        const yqlora::Vec3 forward = node3D().worldForward();
        const yqlora::Vec3 chest = node3D().worldPosition() + yqlora::Vec3(0.0f, kChestHeight, 0.0f);
        const auto hit = physics().sphereCast(chest, radius, forward, reach, {.ignore = {node().id()}});
        yqlora::Node* struck = hit ? scene().find(hit->node) : nullptr;
        if (!struck) {
            return;
        }
        if (auto* ragdoll = struck->getComponent<yqlora::Ragdoll>(); ragdoll && hit->link >= 0) {
            ragdoll->addImpulse(hit->link, forward * impulse, hit->point);
        }
        if (auto* foliage = struck->getComponent<yqlora::Foliage>()) {
            if (const auto instance = foliage->instanceAt(*hit)) {
                foliage->remove(*instance);
            }
        }
        for (yqlora::Node* owner = struck; owner; owner = owner->parent()) {
            if (auto* health = owner->getComponent<yqlora::Health>()) {
                health->damage(damage, {node().id()});
                break;
            }
        }
        auto* flash = dynamic_cast<yqlora::Node3D*>(scene().find(sparks));
        if (auto* emitter = flash ? flash->getComponent<yqlora::ParticleEmitter>() : nullptr) {
            flash->setWorldPosition(hit->point);
            emitter->emit(kImpactParticles);
        }
        ai().noise(hit->point, noise, {node().id()});
    }

    float m_untilHit = -1.0f;
    float m_untilReady = 0.0f;
    float m_layerLeft = 0.0f;
};

} // namespace

YQLORA_REGISTER_SCRIPT(PlayerPunch).method("punchNow", &PlayerPunch::punchNow);
