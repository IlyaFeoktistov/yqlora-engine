#pragma once

#include "yqlora/camera/CameraRig.hpp"

namespace yqlora {

// План на месте: стоит там, где стоит его узел; с lookAtTarget
// поворачивается за целью (камера наблюдения, план катсцены).
class YQLORA_API StaticCamera final : public CameraRig {
public:
    YQLORA_TYPE(StaticCamera, CameraRig)

    bool lookAtTarget() const
    {
        return m_lookAtTarget;
    }

    void setLookAtTarget(bool look)
    {
        m_lookAtTarget = look;
    }

protected:
    std::optional<Pose> wantedPose() const override;

private:
    bool m_lookAtTarget = true;
};

} // namespace yqlora
