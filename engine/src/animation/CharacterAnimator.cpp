#include "yqlora/animation/CharacterAnimator.hpp"

#include "yqlora/gameplay/PlayerController.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Медленнее этого персонаж стоит, м/с.
constexpr float kMoveThreshold = 0.15f;
// Постоянная времени сглаживания скорости, с: на ступеньках контроллер в
// отдельные кадры почти не сдвигается, и без сглаживания ходьба сменялась бы
// стойкой и начиналась заново каждые несколько кадров - ноги замирали.
constexpr float kSpeedSmoothing = 0.12f;
// Скорость шага не уходит дальше этих долей от записанной: на месте ноги
// не замирают, на большой скорости не мелькают.
constexpr float kMinStepRate = 0.5f;
constexpr float kMaxStepRate = 2.0f;

Ref<AnimationData> first(std::initializer_list<Ref<AnimationData>> choices)
{
    for (const Ref<AnimationData>& choice : choices) {
        if (choice.id != 0) {
            return choice;
        }
    }

    return {};
}

} // namespace

AnimationPlayer* CharacterAnimator::findPlayer() const
{
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (scene && player.node != 0) {
        return scene->find(player);
    }
    if (!owner()) {
        return nullptr;
    }

    return owner()->findComponentInChildren<AnimationPlayer>();
}

void CharacterAnimator::onUpdate(float deltaSeconds)
{
    const auto* controller = owner() ? owner()->getComponent<CharacterController>() : nullptr;
    AnimationPlayer* target = findPlayer();
    if (!controller || !target) {
        return;
    }
    const auto* walker = owner()->getComponent<PlayerController>();
    // У игрока - скорость, которую он просит: она ровная. Иначе - сдвиг
    // контроллера, сглаженный.
    const Vec3 velocity = walker ? walker->velocity() : controller->velocity();
    const float measured = std::sqrt(velocity.x * velocity.x + velocity.z * velocity.z);
    const float smoothing = deltaSeconds > 0.0f ? 1.0f - std::exp(-deltaSeconds / kSpeedSmoothing) : 0.0f;
    m_speed += (measured - m_speed) * smoothing;
    const float speed = walker ? measured : m_speed;
    const bool moving = speed > kMoveThreshold;
    const bool crouching = walker && walker->isCrouching();
    const bool sprinting = walker && walker->isSprinting();

    m_airTime = controller->isGrounded() ? 0.0f : m_airTime + deltaSeconds;
    const bool airborne = walker ? walker->isAirborne() : m_airTime > kGroundGrace;

    Ref<AnimationData> chosen;
    float recorded = 0.0f;
    if (airborne) {
        chosen = first({jump, idle});
    } else if (crouching) {
        chosen = moving ? first({crouchWalk, crouch, walk}) : first({crouch, idle});
        recorded = moving && chosen == crouchWalk ? crouchSpeed : 0.0f;
    } else if (moving && (sprinting || speed > (walkSpeed + runSpeed) * 0.5f)) {
        chosen = first({run, walk});
        recorded = chosen == run ? runSpeed : walkSpeed;
    } else if (moving) {
        chosen = first({walk, run});
        recorded = chosen == walk ? walkSpeed : runSpeed;
    } else {
        chosen = idle;
    }
    target->speed = recorded > 0.0f ? std::clamp(speed / recorded, kMinStepRate, kMaxStepRate) : 1.0f;
    if (chosen == m_current || chosen.id == 0) {
        return;
    }
    m_current = chosen;
    // Новая анимация - с начала, плавно перенимая у прежней.
    target->crossFade(chosen, fade);
}

} // namespace yqlora
