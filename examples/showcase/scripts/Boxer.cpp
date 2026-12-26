#include "Boxer.hpp"

#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/animation/Ragdoll.hpp>
#include <yqlora/audio/AudioSource.hpp>
#include <yqlora/gameplay/Health.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <algorithm>

namespace {

constexpr const char* kLeftAction = "Fire";
constexpr const char* kRightAction = "Aim";
constexpr const char* kPlayerGroup = "player";
// Переход в удар быстрый, обратно в стойку - мягче.
constexpr float kPunchFade = 0.05f;
constexpr float kGuardFade = 0.12f;
constexpr int kImpactParticles = 24;

// Вспышка частиц эмиттера sparks в точке point: эмиттер переносится туда и
// рождает залп. Частицы в мире остаются там, где родились.
void burstAt(yqlora::Scene& scene, yqlora::NodeRef sparks, const yqlora::Vec3& point)
{
    auto* node = dynamic_cast<yqlora::Node3D*>(scene.find(sparks));
    auto* emitter = node ? node->getComponent<yqlora::ParticleEmitter>() : nullptr;
    if (emitter) {
        node->setWorldPosition(point);
        emitter->emit(kImpactParticles);
    }
}

} // namespace

void Boxer::punchLeft()
{
    punch(jab);
}

void Boxer::punchRight()
{
    punch(cross);
}

void Boxer::onEnable()
{
    m_watch.start(*this, [this](yqlora::NodeRef other) {
        const yqlora::Node* entered = scene().find(other);
        if (entered && entered->isInGroup(kPlayerGroup)) {
            m_inside = other;
            showArms(true);
        }
    });
}

void Boxer::onUpdate(float deltaSeconds)
{
    const auto inside = m_watch.inside();
    if (m_inside.id != 0 && std::ranges::find(inside, m_inside) == inside.end()) {
        m_inside = {};
        showArms(false);
    }
    if (m_inside.id == 0) {
        return;
    }
    if (input().wasActionPressed(kLeftAction)) {
        punchLeft();
    } else if (input().wasActionPressed(kRightAction)) {
        punchRight();
    }
    if (m_untilHit >= 0.0f) {
        m_untilHit -= deltaSeconds;
        if (m_untilHit < 0.0f) {
            strike();
        }
    }
    if (m_untilGuard >= 0.0f) {
        m_untilGuard -= deltaSeconds;
        auto* camera = scene().find(armsCamera);
        auto* player = camera ? camera->findComponentInChildren<yqlora::AnimationPlayer>() : nullptr;
        if (m_untilGuard < 0.0f && player) {
            player->crossFade(guard, kGuardFade);
        }
    }
}

void Boxer::onDisable()
{
    m_watch.stop();
    showArms(false);
}

void Boxer::showArms(bool shown)
{
    auto* arms = dynamic_cast<yqlora::Camera3D*>(scene().find(armsCamera));
    if (!arms) {
        return;
    }
    // Руки видны в том же свете, что и мир: экспозиция и угол главной камеры.
    if (const auto* main = dynamic_cast<const yqlora::Camera3D*>(arms->parent())) {
        arms->setExposure(main->exposure());
        arms->setFovDegrees(main->fovDegrees());
    }
    arms->setActive(shown);
    m_untilHit = -1.0f;
    m_untilGuard = -1.0f;
    if (auto* player = arms->findComponentInChildren<yqlora::AnimationPlayer>(); player && shown) {
        player->play(guard);
    }
}

void Boxer::punch(const yqlora::Ref<yqlora::AnimationData>& animation)
{
    auto* camera = scene().find(armsCamera);
    auto* player = camera ? camera->findComponentInChildren<yqlora::AnimationPlayer>() : nullptr;
    // Новый удар - когда прежний уже попал: замах не сбивается кликами.
    if (m_inside.id == 0 || !player || m_untilHit >= 0.0f) {
        return;
    }
    player->crossFade(animation, kPunchFade);
    m_untilHit = hitDelay;
    m_untilGuard = std::max(player->length() - kGuardFade, hitDelay);
}

void Boxer::strike()
{
    const auto* camera = dynamic_cast<const yqlora::Node3D*>(scene().find(armsCamera));
    if (!camera) {
        return;
    }
    const yqlora::Vec3 forward = camera->worldForward();
    const auto hit = physics().sphereCast(camera->worldPosition(), radius, forward, reach, {.ignore = m_inside});
    yqlora::Node* struck = hit ? scene().find(hit->node) : nullptr;
    if (!struck) {
        return;
    }
    if (auto* body = struck->getComponent<yqlora::RigidBody>()) {
        body->addForceAtPoint(forward * impulse, hit->point, yqlora::ForceMode::Impulse);
    }
    // Часть рэгдолла: номер звена - номер части.
    if (auto* ragdoll = struck->getComponent<yqlora::Ragdoll>(); ragdoll && hit->link >= 0) {
        ragdoll->addImpulse(hit->link, forward * impulse, hit->point);
    }
    // Здоровье - у узла персонажа над моделью с рэгдоллом.
    for (yqlora::Node* owner = struck; owner; owner = owner->parent()) {
        if (auto* health = owner->getComponent<yqlora::Health>()) {
            health->damage(damage, m_inside);
            break;
        }
    }
    if (auto* sound = struck->getComponent<yqlora::AudioSource>()) {
        sound->play();
    }
    burstAt(scene(), impactSparks, hit->point);
}

YQLORA_REGISTER_SCRIPT(Boxer).method("punchLeft", &Boxer::punchLeft).method("punchRight", &Boxer::punchRight);
