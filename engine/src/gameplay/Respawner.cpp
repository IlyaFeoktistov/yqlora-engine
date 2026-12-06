#include "yqlora/gameplay/Respawner.hpp"

#include "yqlora/gameplay/Health.hpp"
#include "yqlora/gameplay/PlayerController.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

void Respawner::setDelay(float seconds)
{
    m_delay = std::max(seconds, 0.0f);
}

void Respawner::onStart()
{
    if (const auto* node = dynamic_cast<const Node3D*>(owner())) {
        m_start = poseOf(node->worldMatrix());
    }
}

void Respawner::onDisable()
{
    m_waiting = false;
    m_wasDead = false;
}

void Respawner::onUpdate(float deltaSeconds)
{
    // Смерть - по переходу, а не подпиской: Health могли добавить позже.
    const Health* health = owner()->getComponent<Health>();
    const bool dead = health && health->isDead();
    if (dead && !m_wasDead) {
        m_waiting = true;
        m_remaining = m_delay;
    }
    m_wasDead = dead;
    if (!m_waiting) {
        return;
    }
    m_remaining -= deltaSeconds;
    if (m_remaining <= 0.0f) {
        respawn();
    }
}

Pose Respawner::target() const
{
    const Scene* scene = owner()->scene();
    for (const NodeRef& ref : {m_checkpoint, m_spawnPoint}) {
        if (const auto* point = scene ? scene->find<Node3D>(ref) : nullptr) {
            return poseOf(point->worldMatrix());
        }
    }

    return m_start;
}

void Respawner::respawn()
{
    auto* node = dynamic_cast<Node3D*>(owner());
    if (!node) {
        return;
    }
    m_waiting = false;
    const Pose pose = target();
    if (auto* body = node->getComponent<RigidBody>()) {
        body->teleport(pose.position, pose.rotation);
        body->setVelocity(Vec3(0.0f));
        body->setAngularVelocity(Vec3(0.0f));
    } else {
        // Персонаж (CharacterController) встаёт туда, где узел, перед
        // следующим движением.
        node->setWorldMatrix(worldWithPose(node->worldMatrix(), pose));
    }
    if (auto* walker = node->getComponent<PlayerController>()) {
        walker->setVelocity(Vec3(0.0f));
    }
    if (Health* health = node->getComponent<Health>()) {
        health->revive();
    }
    m_wasDead = false;
    onRespawned.emit();
}

} // namespace yqlora
