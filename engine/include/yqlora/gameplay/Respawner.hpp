#pragma once

#include "yqlora/math/Pose.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

namespace yqlora {

inline constexpr float kDefaultRespawnDelay = 1.0f;

// Возрождение: после смерти (Health на узле стал мёртвым) или по respawn()
// через delay секунд переносит узел в последнюю точку возрождения, гасит
// скорость (RigidBody, PlayerController) и возвращает к жизни (revive).
// Точка - последний пройденный Checkpoint, до него spawnPoint, а без него -
// где узел стоял в начале игры. Между запусками точки не хранятся.
class YQLORA_API Respawner final : public Component {
public:
    YQLORA_TYPE(Respawner, Component)

    // Узел, у которого возрождаться до первой контрольной точки; пусто -
    // начальное положение.
    const NodeRef& spawnPoint() const
    {
        return m_spawnPoint;
    }

    void setSpawnPoint(const NodeRef& node)
    {
        m_spawnPoint = node;
    }

    float delay() const
    {
        return m_delay;
    }

    void setDelay(float seconds);

    // Возродиться сейчас, без задержки.
    void respawn();

    // Точка возрождения теперь узел node (так делает Checkpoint); пусто -
    // снова spawnPoint.
    void setCheckpoint(const NodeRef& node)
    {
        m_checkpoint = node;
    }

    const NodeRef& checkpoint() const
    {
        return m_checkpoint;
    }

    // Ждёт возрождения после смерти.
    bool isWaiting() const
    {
        return m_waiting;
    }

    Event<> onRespawned;

protected:
    void onStart() override;
    void onDisable() override;
    void onUpdate(float deltaSeconds) override;

private:
    Pose target() const;

    NodeRef m_spawnPoint;
    float m_delay = kDefaultRespawnDelay;
    NodeRef m_checkpoint;
    Pose m_start;
    bool m_waiting = false;
    float m_remaining = 0.0f;
    bool m_wasDead = false;
};

} // namespace yqlora
