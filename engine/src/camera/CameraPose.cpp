#include "yqlora/camera/CameraPose.hpp"

#include <glm/common.hpp>

#include <algorithm>

namespace yqlora {

float cameraBlendProgress(const CameraBlend& blend, float elapsed)
{
    if (blend.curve == CameraBlendCurve::Cut || blend.seconds <= 0.0f) {
        return 1.0f;
    }
    const float t = std::clamp(elapsed / blend.seconds, 0.0f, 1.0f);
    if (blend.curve == CameraBlendCurve::EaseInOut) {
        return glm::smoothstep(0.0f, 1.0f, t);
    }

    return t;
}

CameraPose blendCameraPoses(const CameraPose& a, const CameraPose& b, float t)
{
    return {blendPoses(a.pose, b.pose, t), glm::mix(a.fov, b.fov, t)};
}

} // namespace yqlora
