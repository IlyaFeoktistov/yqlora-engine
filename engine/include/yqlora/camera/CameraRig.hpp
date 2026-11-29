#pragma once

#include "yqlora/camera/CameraPose.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"

#include <cstdint>
#include <optional>

namespace yqlora {

class CameraDirector;
class CameraSystem;
class Node3D;

// Какой переход ведёт камеру режиссёра к ригу: Default - переход режиссёра
// по умолчанию, Custom - свой у рига (blendIn).
enum class RigBlend : std::uint8_t {
    Default,
    Custom,
};

// Риг камеры: одно поведение (полёт, вид от первого лица, следование за
// целью, план на месте). Каждый кадр, после onLateUpdate компонентов, риг
// считает позу и ставит в неё свой узел, поэтому риг на узле Camera3D сам
// водит камеру. Узел с CameraDirector риг не двигает: им водит режиссёр,
// выбирая между ригами. Устройство - docs/architecture/cameras.md.
class YQLORA_API CameraRig : public Component {
public:
    YQLORA_TYPE(CameraRig, Component)

    // Режиссёр берёт включённый риг с наибольшим приоритетом.
    int priority() const
    {
        return m_priority;
    }

    void setPriority(int priority)
    {
        m_priority = priority;
    }

    RigBlend blend() const
    {
        return m_blend;
    }

    void setBlend(RigBlend blend)
    {
        m_blend = blend;
    }

    const CameraBlend& blendIn() const
    {
        return m_blendIn;
    }

    void setBlendIn(const CameraBlend& blend);

    // Угол обзора, который риг даёт камере, градусы; 0 - угол камеры.
    float fov() const
    {
        return m_fov;
    }

    void setFov(float fov);

    // Риг идёт и во время паузы (масштаб времени 0): камера меню паузы.
    bool unscaledTime() const
    {
        return m_unscaledTime;
    }

    void setUnscaledTime(bool unscaled)
    {
        m_unscaledTime = unscaled;
    }

    // Узел, за которым риг следит или на который смотрит.
    const NodeRef& target() const
    {
        return m_target;
    }

    void setTarget(const NodeRef& target)
    {
        m_target = target;
    }

    // Сглаживание положения и поворота: секунды, за которые риг проходит
    // половину пути к нужной позе; 0 - сразу.
    float positionSmoothing() const
    {
        return m_positionSmoothing;
    }

    void setPositionSmoothing(float seconds);

    float rotationSmoothing() const
    {
        return m_rotationSmoothing;
    }

    void setRotationSmoothing(float seconds);

    // Поза последнего кадра.
    const CameraPose& pose() const
    {
        return m_pose;
    }

    // Следующий кадр риг встаёт в нужную позу сразу, без сглаживания:
    // после того, как цель перенесли.
    void snap()
    {
        m_snap = true;
    }

    // Поза, в которую риг встал бы сейчас без ввода, по нынешним узлам,
    // ничего не двигая: гизмо и превью рига в редактируемой сцене. Риги с
    // обзором - как повёрнут узел, третье лицо - за спиной цели. fov - угол
    // рига (0 - угол камеры). nullopt - встать некуда (нет цели).
    std::optional<CameraPose> restPose() const;

    // Переход к этому ригу: свой или defaultBlend режиссёра.
    const CameraBlend& blendFrom(const CameraBlend& defaultBlend) const
    {
        return m_blend == RigBlend::Custom ? m_blendIn : defaultBlend;
    }

protected:
    CameraRig() = default;

    // Шаг рига перед wantedPose: риг с вводом копит здесь поворот и
    // скорость за deltaSeconds.
    virtual void step(float /*deltaSeconds*/)
    {
    }

    // Сглаживание положения применяет база ко всей позе. false - риг
    // применяет positionSmoothing сам и к своей части позы: камера от
    // третьего лица сглаживает опору, а стена приближает её сразу.
    virtual bool smoothsPosition() const
    {
        return true;
    }

    // В этом кадре риг встанет в позу сразу (snap, включение).
    bool snapping() const
    {
        return m_snap;
    }

    // Поза, в которую риг хочет встать сейчас, до сглаживания; nullopt -
    // встать некуда (нет цели), риг остаётся где был.
    virtual std::optional<Pose> wantedPose() const = 0;

    // См. restPose; по умолчанию - wantedPose, у ригов без своего состояния
    // это одно и то же.
    virtual std::optional<Pose> poseAtRest() const
    {
        return wantedPose();
    }

    // Узел цели и узел самого рига; nullptr - их нет или они не Node3D.
    const Node3D* targetNode() const;
    const Node3D* ownNode() const;

    void onEnable() override;
    void onEnterScene() override;
    void onExitScene() override;

private:
    friend class CameraDirector;
    friend class CameraSystem;

    // Шаг рига на deltaSeconds; false - позы нет.
    bool advance(float deltaSeconds);

    int m_priority = 0;
    RigBlend m_blend = RigBlend::Default;
    CameraBlend m_blendIn;
    float m_fov = 0.0f;
    bool m_unscaledTime = false;
    NodeRef m_target;
    float m_positionSmoothing = 0.0f;
    float m_rotationSmoothing = 0.0f;
    CameraPose m_pose;
    bool m_snap = true;
    // Когда риг включился последний раз (CameraSystem::nextEnableOrder): при
    // равном приоритете режиссёр берёт включённый позже.
    std::uint64_t m_enableOrder = 0;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::RigBlend, "Default", "Custom")
