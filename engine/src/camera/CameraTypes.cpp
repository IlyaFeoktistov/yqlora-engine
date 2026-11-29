#include "yqlora/camera/CameraTypes.hpp"

#include "yqlora/camera/CameraDirector.hpp"
#include "yqlora/camera/CameraRig.hpp"
#include "yqlora/camera/CameraSystem.hpp"
#include "yqlora/camera/FollowCamera.hpp"
#include "yqlora/camera/StaticCamera.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/scene/Node3D.hpp"

namespace yqlora {

void registerCameraTypes(TypeRegistry& registry)
{
    registry.registerSystem<CameraSystem>();

    registry.registerComponent<CameraRig>()
        .category(std::string(categories::kCameras))
        .requiresNode<Node3D>()
        .property("priority", &CameraRig::priority, &CameraRig::setPriority)
        .property("blend", &CameraRig::blend, &CameraRig::setBlend)
        .property("blendIn", &CameraRig::blendIn, &CameraRig::setBlendIn)
        .shownWhen("blend", {"Custom"})
        .property("fov", &CameraRig::fov, &CameraRig::setFov, PropertyHint::Angle)
        .range(0.0f, kMaxCameraFov)
        .property("unscaledTime", &CameraRig::unscaledTime, &CameraRig::setUnscaledTime)
        .property("target", &CameraRig::target, &CameraRig::setTarget)
        .property("positionSmoothing", &CameraRig::positionSmoothing, &CameraRig::setPositionSmoothing)
        .min(0.0f)
        .property("rotationSmoothing", &CameraRig::rotationSmoothing, &CameraRig::setRotationSmoothing)
        .min(0.0f)
        .method("snap", &CameraRig::snap);
    registry.registerComponent<StaticCamera>()
        .property("lookAtTarget", &StaticCamera::lookAtTarget, &StaticCamera::setLookAtTarget);
    registry.registerComponent<FollowCamera>()
        .property("offset", &FollowCamera::offset, &FollowCamera::setOffset)
        .property("offsetSpace", &FollowCamera::offsetSpace, &FollowCamera::setOffsetSpace)
        .property("lookAtTarget", &FollowCamera::lookAtTarget, &FollowCamera::setLookAtTarget);

    registry.registerComponent<CameraDirector>()
        .category(std::string(categories::kCameras))
        .requiresNode<Camera3D>()
        .property("defaultBlend", &CameraDirector::defaultBlend, &CameraDirector::setDefaultBlend)
        .method("activeRig", &CameraDirector::activeRig)
        .method("isBlending", &CameraDirector::isBlending)
        .method("cut", &CameraDirector::cut)
        .event("onRigChanged", &CameraDirector::onRigChanged, {"previous", "current"});
}

} // namespace yqlora
