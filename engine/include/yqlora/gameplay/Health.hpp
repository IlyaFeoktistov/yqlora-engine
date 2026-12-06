#pragma once

#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

namespace yqlora {

inline constexpr float kDefaultMaxHealth = 100.0f;
inline constexpr float kDefaultInvulnerableTime = 0.5f;
inline constexpr float kDefaultRegenDelay = 3.0f;

// Здоровье: урон, лечение, смерть и возвращение к жизни. Кто и почему
// наносит урон, решает игра (оружие, зоны урона, падение); компонент только
// считает и сообщает событиями.
class YQLORA_API Health final : public Component {
public:
    YQLORA_TYPE(Health, Component)

    float maxHealth() const
    {
        return m_maxHealth;
    }

    // Текущее здоровье опускается до нового предела.
    void setMaxHealth(float maxHealth);

    float health() const
    {
        return m_health;
    }

    // Ставит здоровье от 0 до maxHealth без событий и без смерти: так
    // задают начальное. Урон и лечение в игре - damage и heal.
    void setHealth(float health);

    // Сколько секунд после урона новый урон не проходит; 0 - проходит всегда.
    float invulnerableTime() const
    {
        return m_invulnerableTime;
    }

    void setInvulnerableTime(float seconds);

    // Восстановление, единиц в секунду; 0 - не восстанавливается.
    float regenPerSecond() const
    {
        return m_regenPerSecond;
    }

    void setRegenPerSecond(float perSecond);

    // Через сколько секунд без урона начинается восстановление.
    float regenDelay() const
    {
        return m_regenDelay;
    }

    void setRegenDelay(float seconds);

    // Узел уничтожается после onDied: враг, ящик.
    bool destroyOnDeath() const
    {
        return m_destroyOnDeath;
    }

    void setDestroyOnDeath(bool destroy)
    {
        m_destroyOnDeath = destroy;
    }

    // Отнимает amount, source - кто нанёс (пусто - неизвестно). false, если
    // урон не прошёл: мёртв, неуязвим после прошлого урона или amount не
    // больше 0. Здоровье не уходит ниже 0; дошло до 0 - смерть.
    bool damage(float amount, NodeRef source);
    // Прибавляет amount, не выше maxHealth. Мёртвого не лечит.
    void heal(float amount);
    // Смерть сразу, мимо неуязвимости.
    void kill();
    // Мёртвый снова жив с полным здоровьем.
    void revive();

    bool isDead() const
    {
        return m_dead;
    }

    // Сколько урон отнял на самом деле (не больше, чем было здоровья).
    Event<float, NodeRef> onDamaged;
    Event<float> onHealed;
    Event<> onDied;
    Event<> onRevived;

protected:
    void onStart() override;
    void onUpdate(float deltaSeconds) override;

private:
    void die();

    float m_maxHealth = kDefaultMaxHealth;
    float m_health = kDefaultMaxHealth;
    float m_invulnerableTime = kDefaultInvulnerableTime;
    float m_regenPerSecond = 0.0f;
    float m_regenDelay = kDefaultRegenDelay;
    bool m_destroyOnDeath = false;
    bool m_dead = false;
    // Секунды с последнего урона.
    float m_sinceDamage = 0.0f;
    bool m_damagedOnce = false;
};

} // namespace yqlora
