#pragma once

// Бокс на ринге: скрипт на зоне ринга. Пока игрок внутри, включена камера
// рук armsCamera (вторая камера, рисует только слой рук поверх мира, руки не
// уходят в стены), левая кнопка мыши (Fire) бьёт прямой левой, правая (Aim)
// - правой. В момент удара от камеры вперёд проходит шар радиуса radius на
// reach метров: тело, в которое он попал, получает импульс, его
// AudioSource звучит, а у его Health удар отнимает damage.

#include <yqlora/animation/Animation.hpp>
#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/reflection/Property.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scripting/Script.hpp>

class Boxer : public yqlora::Script {
public:
    YQLORA_SCRIPT(Boxer)

    yqlora::NodeRef armsCamera;
    yqlora::Ref<yqlora::AnimationData> guard;
    yqlora::Ref<yqlora::AnimationData> jab;
    yqlora::Ref<yqlora::AnimationData> cross;
    float reach = 1.1f;
    float radius = 0.15f;
    float impulse = 60.0f;
    float hitDelay = 0.1f;
    float damage = 20.0f;
    yqlora::NodeRef impactSparks;

    YQLORA_FIELDS(
        field("armsCamera", &Boxer::armsCamera)
            .tooltip("The camera that draws only the arms, with the arms model under it"),
        field("guard", &Boxer::guard).tooltip("The stance between punches, repeated"),
        field("jab", &Boxer::jab).tooltip("A straight punch with the left hand"),
        field("cross", &Boxer::cross).tooltip("A straight punch with the right hand"),
        field("reach", &Boxer::reach).min(0.1f).tooltip("How far a punch reaches from the camera, m"),
        field("radius", &Boxer::radius).min(0.01f).tooltip("Radius of the fist for hitting, m"),
        field("impulse", &Boxer::impulse).min(0.0f).tooltip("Impulse of a punch, N*s"),
        field("hitDelay", &Boxer::hitDelay).min(0.0f).tooltip("Seconds from the start of a punch to the hit"),
        field("damage", &Boxer::damage).min(0.0f).tooltip("Health a punch takes from the one it hits"),
        field("impactSparks", &Boxer::impactSparks)
            .tooltip("Particle emitter moved to where a punch lands and fired once")
    )

    // Удар левой (jab) и правой (cross), если игрок на ринге.
    void punchLeft();
    void punchRight();

protected:
    void onEnable() override;
    void onUpdate(float deltaSeconds) override;
    void onDisable() override;

private:
    void showArms(bool shown);
    void punch(const yqlora::Ref<yqlora::AnimationData>& animation);
    void strike();

    yqlora::TriggerWatch m_watch;
    yqlora::NodeRef m_inside;
    // Сколько секунд осталось до попадания начатого удара; меньше нуля - удар не идёт.
    float m_untilHit = -1.0f;
    // Секунды до возврата в стойку.
    float m_untilGuard = -1.0f;
};
