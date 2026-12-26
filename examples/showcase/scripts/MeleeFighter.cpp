// Боец витрины (манекен на ринге, стражник двора): персонаж, которого ведёт
// дерево поведения. Скрипт даёт дереву правила этой игры, которых нет в
// движке: удар (метод punchTarget для CallMethod), падение рэгдоллом от
// последнего удара и возвращение, отдача от каждого удара (полшага назад и
// анимация hit: торс и голова откидываются), а на ринге - ключ доски
// inRingKey, пока игрок на нём. Здоровье и возрождение - готовые Health и Respawner на том
// же узле.

#include <yqlora/ai/BehaviorAgent.hpp>
#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/animation/Ragdoll.hpp>
#include <yqlora/audio/AudioSource.hpp>
#include <yqlora/gameplay/Health.hpp>
#include <yqlora/gameplay/PlayerController.hpp>
#include <yqlora/navigation/NavigationAgent.hpp>
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <string>

namespace {

constexpr const char* kPlayerGroup = "player";
// Удар - если игрок не дальше reach и не сбоку: косинус угла от взгляда.
constexpr float kFacingCosine = 0.5f;
// Удар долетает, если игрок не успел отойти дальше этого сверх reach.
constexpr float kReachSlack = 0.3f;
// Толчок падающего немного вверх: отлетает, а не скользит по полу.
constexpr float kKnockbackLift = 0.35f;
constexpr float kPunchFade = 0.06f;
constexpr int kImpactParticles = 24;
// Где у игрока грудь и насколько она перед осью его тела, м.
constexpr float kChestHeight = 1.35f;
constexpr float kBodyRadius = 0.25f;

class MeleeFighter : public yqlora::Script {
public:
    YQLORA_SCRIPT(MeleeFighter)

    yqlora::NodeRef ring;
    float ringHalfSize = 2.3f;
    std::string inRingKey = "inRing";
    yqlora::Ref<yqlora::AnimationData> punch;
    std::string punchLayer = "Punch";
    yqlora::NodeRef chest;
    float damage = 12.0f;
    float reach = 1.3f;
    float hitDelay = 0.15f;
    float knockback = 40.0f;
    yqlora::NodeRef impactSparks;
    float staggerSpeed = 2.5f;
    float staggerSeconds = 0.25f;
    yqlora::Ref<yqlora::AnimationData> hit;
    float playerKnockback = 3.5f;

    YQLORA_FIELDS(
        field("ring", &MeleeFighter::ring).tooltip("The centre of the ring the fighter keeps to; empty - no ring"),
        field("ringHalfSize", &MeleeFighter::ringHalfSize).min(0.1f).tooltip("Half the side of the ring, m"),
        field("inRingKey", &MeleeFighter::inRingKey)
            .tooltip("Blackboard key that is true while the player is in the ring"),
        field("punch", &MeleeFighter::punch).tooltip("The punch, played on the upper body"),
        field("punchLayer", &MeleeFighter::punchLayer).tooltip("Animation layer of the upper body"),
        field("chest", &MeleeFighter::chest).tooltip("The bone the last punch pushes back when the fighter falls"),
        field("damage", &MeleeFighter::damage).min(0.0f).tooltip("Health a punch takes from the player"),
        field("reach", &MeleeFighter::reach).min(0.1f).tooltip("How far a punch reaches, m"),
        field("hitDelay", &MeleeFighter::hitDelay).min(0.0f).tooltip("Seconds from the start of a punch to the hit"),
        field("knockback", &MeleeFighter::knockback)
            .min(0.0f)
            .tooltip("Impulse of the last punch on the falling body, N*s"),
        field("impactSparks", &MeleeFighter::impactSparks).tooltip("Particle emitter fired where a punch lands"),
        field("staggerSpeed", &MeleeFighter::staggerSpeed)
            .min(0.0f)
            .tooltip("How fast a hit drives the fighter back, m/s"),
        field("staggerSeconds", &MeleeFighter::staggerSeconds)
            .min(0.0f)
            .tooltip("How long the fighter staggers back after a hit"),
        field("hit", &MeleeFighter::hit).tooltip("The reaction to a missed punch, played on the upper body"),
        field("playerKnockback", &MeleeFighter::playerKnockback)
            .min(0.0f)
            .tooltip("Speed a punch gives the player away from the fighter, m/s")
    )

    // Ударить игрока, если он рядом и впереди: true - удар начат.
    bool punchTarget()
    {
        const yqlora::Node3D* target = player();
        if (!target || m_untilHit >= 0.0f || dead()) {
            return false;
        }
        const yqlora::Vec3 offset = flat(target->worldPosition() - node3D().worldPosition());
        const float distance = glm::length(offset);
        if (distance > reach
            || (distance > 0.0f && glm::dot(offset / distance, node3D().worldForward()) < kFacingCosine)) {
            return false;
        }
        if (auto* animation = node().findComponentInChildren<yqlora::AnimationPlayer>()) {
            animation->playLayer(punchLayer, punch, kPunchFade);
        }
        m_layerLeft = lengthOf(punch);
        m_untilHit = hitDelay;

        return true;
    }

protected:
    void onStart() override
    {
        auto* health = node().getComponent<yqlora::Health>();
        if (!health) {
            return;
        }
        health->onDamaged
            .connect(
                *this,
                [this](float, yqlora::NodeRef source) {
                    if (const auto* attacker = dynamic_cast<const yqlora::Node3D*>(scene().find(source))) {
                        m_lastHitFrom = attacker->worldPosition();
                    }
                    reel();
                }
            )
            .release();
        health->onDied
            .connect(
                *this,
                [this] {
                    fall();
                }
            )
            .release();
        health->onRevived
            .connect(
                *this,
                [this] {
                    standUp();
                }
            )
            .release();
    }

    void onUpdate(float deltaSeconds) override
    {
        const yqlora::Node3D* target = player();
        auto* agent = node().getComponent<yqlora::BehaviorAgent>();
        if (agent && ring.id != 0) {
            agent->blackboard().set(inRingKey, target != nullptr && inRing(target->worldPosition()));
        }
        if (m_untilHit >= 0.0f) {
            m_untilHit -= deltaSeconds;
            if (m_untilHit < 0.0f) {
                strike();
            }
        }
        stagger(deltaSeconds);
        // Проигравший игрок возрождается в начале: бой начинается заново.
        auto* playerHealth = target ? target->getComponent<yqlora::Health>() : nullptr;
        auto* health = node().getComponent<yqlora::Health>();
        if (playerHealth && health && playerHealth->isDead() && !health->isDead()) {
            health->heal(health->maxHealth());
        }
    }

private:
    static yqlora::Vec3 flat(const yqlora::Vec3& vector)
    {
        return {vector.x, 0.0f, vector.z};
    }

    const yqlora::Node3D* player() const
    {
        for (yqlora::Node* candidate : scene().group(kPlayerGroup)) {
            if (auto* body = dynamic_cast<const yqlora::Node3D*>(candidate)) {
                return body;
            }
        }

        return nullptr;
    }

    bool inRing(const yqlora::Vec3& position) const
    {
        const auto* centre = dynamic_cast<const yqlora::Node3D*>(scene().find(ring));
        if (!centre) {
            return false;
        }
        const yqlora::Vec3 offset = position - centre->worldPosition();

        return std::abs(offset.x) <= ringHalfSize && std::abs(offset.z) <= ringHalfSize;
    }

    bool dead() const
    {
        const auto* health = node().getComponent<yqlora::Health>();

        return health && health->isDead();
    }

    void strike()
    {
        const yqlora::Node3D* target = player();
        if (!target || dead()) {
            return;
        }
        const float distance = glm::length(flat(target->worldPosition() - node3D().worldPosition()));
        if (distance > reach + kReachSlack) {
            return;
        }
        if (auto* health = target->getComponent<yqlora::Health>()) {
            health->damage(damage, {node().id()});
        }
        // От удара игрок отшатывается назад.
        if (auto* walker = target->getComponent<yqlora::PlayerController>()) {
            const yqlora::Vec3 away = glm::normalize(flat(target->worldPosition() - node3D().worldPosition()));
            walker->setVelocity(walker->velocity() + away * playerKnockback);
        }
        if (auto* sound = node().getComponent<yqlora::AudioSource>()) {
            sound->play();
        }
        // Вспышка у груди игрока, со стороны бойца.
        auto* sparks = dynamic_cast<yqlora::Node3D*>(scene().find(impactSparks));
        auto* emitter = sparks ? sparks->getComponent<yqlora::ParticleEmitter>() : nullptr;
        if (emitter) {
            const yqlora::Vec3 towards = glm::normalize(flat(node3D().worldPosition() - target->worldPosition()));
            sparks->setWorldPosition(
                target->worldPosition() + yqlora::Vec3(0.0f, kChestHeight, 0.0f) + towards * kBodyRadius
            );
            emitter->emit(kImpactParticles);
        }
    }

    // Удар, после которого боец ещё стоит: полшага назад от ударившего и
    // анимация попадания на верхней половине тела.
    void reel()
    {
        if (dead()) {
            return;
        }
        const yqlora::Vec3 away = awayFromHit();
        m_staggerLeft = staggerSeconds;
        m_staggerDirection = away;
        if (auto* walker = node().getComponent<yqlora::NavigationAgent>()) {
            walker->stop();
        }
        // Попадание сбивает и собственный замах.
        m_untilHit = -1.0f;
        if (auto* animation = node().findComponentInChildren<yqlora::AnimationPlayer>()) {
            animation->playLayer(punchLayer, hit, kPunchFade);
            m_layerLeft = lengthOf(hit);
        }
    }

    void stagger(float deltaSeconds)
    {
        if (m_staggerLeft > 0.0f) {
            // Скорость спадает к концу: толчок, а не скольжение.
            const float share = m_staggerLeft / staggerSeconds;
            m_staggerLeft -= deltaSeconds;
            if (auto* controller = node().getComponent<yqlora::CharacterController>()) {
                controller->move(m_staggerDirection * staggerSpeed * share, deltaSeconds);
            }
        }
        // Удар и попадание проигрываются на слое один раз: клип зациклен, слой снимается.
        if (m_layerLeft > 0.0f) {
            m_layerLeft -= deltaSeconds;
            auto* animation = node().findComponentInChildren<yqlora::AnimationPlayer>();
            if (m_layerLeft <= 0.0f && animation) {
                animation->stopLayer(punchLayer, kPunchFade);
            }
        }
    }

    float lengthOf(const yqlora::Ref<yqlora::AnimationData>& animation) const
    {
        const auto* player = node().findComponentInChildren<yqlora::AnimationPlayer>();

        return player ? player->length(animation) : 0.0f;
    }

    yqlora::Vec3 awayFromHit() const
    {
        const yqlora::Vec3 away = flat(node3D().worldPosition() - m_lastHitFrom);
        const float length = glm::length(away);

        return length > 0.0f ? away / length : -node3D().worldForward();
    }

    // Последний удар: тело обмякает, грудь отлетает от ударившего.
    void fall()
    {
        m_untilHit = -1.0f;
        m_staggerLeft = 0.0f;
        m_layerLeft = 0.0f;
        if (auto* agent = node().getComponent<yqlora::BehaviorAgent>()) {
            agent->setPaused(true);
        }
        if (auto* walker = node().getComponent<yqlora::NavigationAgent>()) {
            walker->stop();
        }
        auto* ragdoll = node().findComponentInChildren<yqlora::Ragdoll>();
        if (!ragdoll) {
            return;
        }
        ragdoll->setMode(yqlora::RagdollMode::Limp);
        const int part = ragdoll->partOf(chest);
        const yqlora::Vec3 away = awayFromHit();
        if (part >= 0) {
            const yqlora::Vec3 push = glm::normalize(away + yqlora::Vec3(0.0f, kKnockbackLift, 0.0f)) * knockback;
            ragdoll->addImpulse(part, push, ragdoll->partPosition(part));
        }
    }

    void standUp()
    {
        if (auto* ragdoll = node().findComponentInChildren<yqlora::Ragdoll>()) {
            ragdoll->setMode(yqlora::RagdollMode::Animated);
        }
        if (auto* agent = node().getComponent<yqlora::BehaviorAgent>()) {
            agent->restart();
            agent->setPaused(false);
        }
    }

    // Сколько секунд осталось до попадания начатого удара; меньше нуля - удар не идёт.
    float m_untilHit = -1.0f;
    yqlora::Vec3 m_lastHitFrom{0.0f};
    float m_staggerLeft = 0.0f;
    yqlora::Vec3 m_staggerDirection{0.0f};
    // Сколько секунд ещё играет слой удара или попадания.
    float m_layerLeft = 0.0f;
};

} // namespace

YQLORA_REGISTER_SCRIPT(MeleeFighter).method("punchTarget", &MeleeFighter::punchTarget);
