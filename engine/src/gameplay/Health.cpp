#include "yqlora/gameplay/Health.hpp"

#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

void Health::setMaxHealth(float maxHealth)
{
    m_maxHealth = std::max(maxHealth, 0.0f);
    m_health = std::min(m_health, m_maxHealth);
}

void Health::setHealth(float health)
{
    m_health = std::clamp(health, 0.0f, m_maxHealth);
}

void Health::setInvulnerableTime(float seconds)
{
    m_invulnerableTime = std::max(seconds, 0.0f);
}

void Health::setRegenPerSecond(float perSecond)
{
    m_regenPerSecond = std::max(perSecond, 0.0f);
}

void Health::setRegenDelay(float seconds)
{
    m_regenDelay = std::max(seconds, 0.0f);
}

void Health::onStart()
{
    m_dead = m_health <= 0.0f;
    m_damagedOnce = false;
    m_sinceDamage = 0.0f;
}

bool Health::damage(float amount, NodeRef source)
{
    const bool invulnerable = m_damagedOnce && m_sinceDamage < m_invulnerableTime;
    if (m_dead || invulnerable || amount <= 0.0f) {
        return false;
    }
    const float taken = std::min(amount, m_health);
    m_health -= taken;
    m_damagedOnce = true;
    m_sinceDamage = 0.0f;
    onDamaged.emit(taken, source);
    if (m_health <= 0.0f) {
        die();
    }

    return true;
}

void Health::heal(float amount)
{
    if (m_dead || amount <= 0.0f || m_health >= m_maxHealth) {
        return;
    }
    const float added = std::min(amount, m_maxHealth - m_health);
    m_health += added;
    onHealed.emit(added);
}

void Health::kill()
{
    if (m_dead) {
        return;
    }
    m_health = 0.0f;
    die();
}

void Health::revive()
{
    if (!m_dead) {
        return;
    }
    m_dead = false;
    m_health = m_maxHealth;
    m_damagedOnce = false;
    onRevived.emit();
}

void Health::die()
{
    m_dead = true;
    onDied.emit();
    // Подписчик onDied мог уже вернуть к жизни.
    if (m_dead && m_destroyOnDeath) {
        if (Scene* scene = owner()->scene()) {
            scene->destroy(*owner());
        }
    }
}

void Health::onUpdate(float deltaSeconds)
{
    m_sinceDamage += deltaSeconds;
    const bool resting = !m_damagedOnce || m_sinceDamage >= m_regenDelay;
    if (!m_dead && resting && m_regenPerSecond > 0.0f) {
        heal(m_regenPerSecond * deltaSeconds);
    }
}

} // namespace yqlora
