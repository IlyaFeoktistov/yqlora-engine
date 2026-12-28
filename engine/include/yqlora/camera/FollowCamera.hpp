#pragma once

#include "yqlora/camera/CameraRig.hpp"

#include <cstdint>

namespace yqlora {

class Spline;

// В чьих осях сдвиг камеры от цели: Target - поворачивается вместе с целью
// (камера за машиной), World - нет (вид сверху, сбоку, изометрия).
enum class FollowSpace : std::uint8_t {
    Target,
    World,
};

// Сдвиг новой камеры от цели: сзади и выше (цель смотрит вдоль -Z), м.
inline constexpr Vec3 kDefaultFollowOffset{0.0f, 2.0f, 5.0f};

// Следует за целью со сдвигом offset; отставание - сглаживание рига. С
// lookAtTarget смотрит на цель, иначе в осях цели повёрнута как цель, а в
// осях мира держит поворот своего узла. С рельсом track (сплайн) камера
// едет по нему, как тележка оператора: стоит в точке рельса, ближайшей к
// месту со сдвигом.
class YQLORA_API FollowCamera final : public CameraRig {
public:
    YQLORA_TYPE(FollowCamera, CameraRig)

    const Vec3& offset() const
    {
        return m_offset;
    }

    void setOffset(const Vec3& offset)
    {
        m_offset = offset;
    }

    FollowSpace offsetSpace() const
    {
        return m_offsetSpace;
    }

    void setOffsetSpace(FollowSpace space)
    {
        m_offsetSpace = space;
    }

    bool lookAtTarget() const
    {
        return m_lookAtTarget;
    }

    void setLookAtTarget(bool look)
    {
        m_lookAtTarget = look;
    }

    // Рельс камеры; пустая ссылка - камера стоит там, куда её ставит сдвиг.
    const ComponentRef<Spline>& track() const
    {
        return m_track;
    }

    void setTrack(const ComponentRef<Spline>& track)
    {
        m_track = track;
    }

protected:
    std::optional<Pose> wantedPose() const override;

private:
    Vec3 m_offset = kDefaultFollowOffset;
    FollowSpace m_offsetSpace = FollowSpace::Target;
    bool m_lookAtTarget = true;
    ComponentRef<Spline> m_track;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::FollowSpace, "Target", "World")
