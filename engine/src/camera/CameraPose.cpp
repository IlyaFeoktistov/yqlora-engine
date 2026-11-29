#include "yqlora/camera/CameraPose.hpp"

#include "yqlora/math/Easing.hpp"

#include <glm/common.hpp>

namespace yqlora {

float cameraBlendProgress(const CameraBlend& blend, float elapsed)
{
    if (blend.curve == CameraBlendCurve::Cut || blend.seconds <= 0.0f) {
        return 1.0f;
    }
    const Easing easing = blend.curve == CameraBlendCurve::EaseInOut ? Easing::EaseInOut : Easing::Linear;

    return math::ease(easing, elapsed / blend.seconds);
}

CameraPose blendCameraPoses(const CameraPose& a, const CameraPose& b, float t)
{
    return {blendPoses(a.pose, b.pose, t), glm::mix(a.fov, b.fov, t)};
}

} // namespace yqlora
