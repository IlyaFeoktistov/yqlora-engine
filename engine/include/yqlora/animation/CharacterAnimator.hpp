#pragma once

#include "yqlora/animation/AnimationPlayer.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/scene/Component.hpp"

namespace yqlora {

// Скорость, с которой сняты ходьба, бег и шаг вприсядку по умолчанию, м/с:
// с такой скоростью персонажа анимация идёт как есть.
inline constexpr float kDefaultAnimatedWalkSpeed = 1.4f;
inline constexpr float kDefaultAnimatedRunSpeed = 3.5f;
inline constexpr float kDefaultAnimatedCrouchSpeed = 0.8f;
inline constexpr float kDefaultCharacterFade = 0.2f;

// Готовый аниматор персонажа: сам выбирает анимацию по движению - покой,
// ходьба, бег, присед, шаг вприсядку, прыжок (и полёт) - и переходит между
// ними плавно (fade). Скорость и землю берёт у CharacterController своего
// узла, присед и бег - у PlayerController, если он есть; играет на
// проигрывателе player, а без него - на первом AnimationPlayer своей ветки
// (модель персонажа под узлом игрока). Ходьба, бег и шаг вприсядку идут
// со скоростью, подогнанной к скорости движения: ноги не скользят. Нет
// какой-то анимации - берётся ближайшая (бега нет - ходьба быстрее). Игра,
// которой нужно своё (удары, лазанье), берёт те же crossFade и слои
// проигрывателя.
class YQLORA_API CharacterAnimator final : public Component {
public:
    YQLORA_TYPE(CharacterAnimator, Component)

    Ref<AnimationData> idle;
    Ref<AnimationData> walk;
    Ref<AnimationData> run;
    Ref<AnimationData> crouch;
    Ref<AnimationData> crouchWalk;
    Ref<AnimationData> jump;
    // Скорости, с которыми сняты анимации ходьбы, бега и шага вприсядку, м/с.
    float walkSpeed = kDefaultAnimatedWalkSpeed;
    float runSpeed = kDefaultAnimatedRunSpeed;
    float crouchSpeed = kDefaultAnimatedCrouchSpeed;
    // Время перехода между анимациями, секунды.
    float fade = kDefaultCharacterFade;
    ComponentRef<AnimationPlayer> player;

    // Анимация, которую он выбрал последней; пусто - ещё ни одной.
    Ref<AnimationData> current() const
    {
        return m_current;
    }

    void onUpdate(float deltaSeconds) override;

private:
    AnimationPlayer* findPlayer() const;

    Ref<AnimationData> m_current;
    // Сколько секунд контроллер без земли (для персонажа без PlayerController).
    float m_airTime = 0.0f;
    // Сглаженная скорость контроллера по земле, м/с.
    float m_speed = 0.0f;
};

} // namespace yqlora
