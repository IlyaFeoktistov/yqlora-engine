#include "yqlora/math/Pose.hpp"

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

namespace yqlora {

Vec3 axisScaleOf(const Mat4& world)
{
    return {glm::length(Vec3(world[0])), glm::length(Vec3(world[1])), glm::length(Vec3(world[2]))};
}

Pose poseOf(const Mat4& world)
{
    const Vec3 scale = axisScaleOf(world);
    const glm::mat3 basis{Vec3(world[0]) / scale.x, Vec3(world[1]) / scale.y, Vec3(world[2]) / scale.z};

    return {Vec3(world[3]), glm::normalize(glm::quat_cast(basis))};
}

Mat4 worldWithPose(const Mat4& world, const Pose& pose)
{
    return glm::translate(Mat4(1.0f), pose.position) * glm::mat4_cast(pose.rotation)
           * glm::scale(Mat4(1.0f), axisScaleOf(world));
}

Pose blendPoses(const Pose& a, const Pose& b, float t)
{
    return {glm::mix(a.position, b.position, t), glm::slerp(a.rotation, b.rotation, t)};
}

std::optional<Quat> lookRotation(const Vec3& direction, const Vec3& up)
{
    const float length = glm::length(direction);
    if (length < math::kEpsilon) {
        return std::nullopt;
    }
    const Vec3 forward = direction / length;
    // Взгляд вдоль верха: верх не задаёт поворот вокруг взгляда, его даёт
    // ось, которая с взглядом точно не совпадает.
    const bool alongUp = glm::length(glm::cross(forward, glm::normalize(up))) < math::kEpsilon;
    const Vec3 upAxis = alongUp ? math::kWorldForward : up;

    return glm::quatLookAt(forward, upAxis);
}

} // namespace yqlora
