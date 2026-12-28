#include "yqlora/camera/CameraTypes.hpp"

#include "yqlora/camera/CameraDirector.hpp"
#include "yqlora/camera/CameraRig.hpp"
#include "yqlora/camera/CameraSystem.hpp"
#include "yqlora/camera/FirstPersonCamera.hpp"
#include "yqlora/camera/FlyCamera.hpp"
#include "yqlora/camera/FollowCamera.hpp"
#include "yqlora/camera/LookCamera.hpp"
#include "yqlora/camera/StaticCamera.hpp"
#include "yqlora/camera/ThirdPersonCamera.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/splines/Spline.hpp"

namespace yqlora {

void registerCameraTypes(TypeRegistry& registry)
{
    registry.registerSystem<CameraSystem>();

    registry.registerComponent<CameraRig>()
        .category(std::string(categories::kCameras))
        .guide(std::string(guides::kCameras))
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
        .property("lookAtTarget", &FollowCamera::lookAtTarget, &FollowCamera::setLookAtTarget)
        .property("track", &FollowCamera::track, &FollowCamera::setTrack);
    registry.registerComponent<LookCamera>()
        .property("inputEnabled", &LookCamera::inputEnabled, &LookCamera::setInputEnabled)
        .property("lookXAction", &LookCamera::lookXAction, &LookCamera::setLookXAction, PropertyHint::InputActionName)
        .property("lookYAction", &LookCamera::lookYAction, &LookCamera::setLookYAction, PropertyHint::InputActionName)
        .property("sensitivity", &LookCamera::sensitivity, &LookCamera::setSensitivity)
        .min(0.0f)
        .property("lookSpeed", &LookCamera::lookSpeed, &LookCamera::setLookSpeed, PropertyHint::Angle)
        .min(0.0f)
        .property("invertY", &LookCamera::invertY, &LookCamera::setInvertY)
        .property("minPitch", &LookCamera::minPitch, &LookCamera::setMinPitch, PropertyHint::Angle)
        .range(-kMaxPitchLimit, kMaxPitchLimit)
        .property("maxPitch", &LookCamera::maxPitch, &LookCamera::setMaxPitch, PropertyHint::Angle)
        .range(-kMaxPitchLimit, kMaxPitchLimit)
        .method("yaw", &LookCamera::yaw)
        .method("pitch", &LookCamera::pitch)
        .method("setYawPitch", &LookCamera::setYawPitch, {{"yaw"}, {"pitch"}})
        .method("addLook", &LookCamera::addLook, {{"x"}, {"y"}})
        .method("forward", &LookCamera::forward);
    registry.registerComponent<FirstPersonCamera>()
        .property("yawNode", &FirstPersonCamera::yawNode, &FirstPersonCamera::setYawNode);
    registry.registerComponent<FlyCamera>()
        .property("moveXAction", &FlyCamera::moveXAction, &FlyCamera::setMoveXAction, PropertyHint::InputActionName)
        .property("moveYAction", &FlyCamera::moveYAction, &FlyCamera::setMoveYAction, PropertyHint::InputActionName)
        .property("upAction", &FlyCamera::upAction, &FlyCamera::setUpAction, PropertyHint::InputActionName)
        .property("downAction", &FlyCamera::downAction, &FlyCamera::setDownAction, PropertyHint::InputActionName)
        .property("sprintAction", &FlyCamera::sprintAction, &FlyCamera::setSprintAction, PropertyHint::InputActionName)
        .property("speed", &FlyCamera::speed, &FlyCamera::setSpeed)
        .min(0.0f)
        .property("sprintMultiplier", &FlyCamera::sprintMultiplier, &FlyCamera::setSprintMultiplier)
        .min(0.0f)
        .property("acceleration", &FlyCamera::acceleration, &FlyCamera::setAcceleration)
        .min(0.0f)
        .property("deceleration", &FlyCamera::deceleration, &FlyCamera::setDeceleration)
        .min(0.0f)
        .method("velocity", &FlyCamera::velocity)
        .method("teleport", &FlyCamera::teleport, {{"position"}});
    registry.registerComponent<ThirdPersonCamera>()
        .property("pivotOffset", &ThirdPersonCamera::pivotOffset, &ThirdPersonCamera::setPivotOffset)
        .property("distance", &ThirdPersonCamera::distance, &ThirdPersonCamera::setDistance)
        .min(0.0f)
        .property("minDistance", &ThirdPersonCamera::minDistance, &ThirdPersonCamera::setMinDistance)
        .min(0.0f)
        .property("maxDistance", &ThirdPersonCamera::maxDistance, &ThirdPersonCamera::setMaxDistance)
        .min(0.0f)
        .property(
            "zoomAction",
            &ThirdPersonCamera::zoomAction,
            &ThirdPersonCamera::setZoomAction,
            PropertyHint::InputActionName
        )
        .property("zoomStep", &ThirdPersonCamera::zoomStep, &ThirdPersonCamera::setZoomStep)
        .min(0.0f)
        .property("zoomSpeed", &ThirdPersonCamera::zoomSpeed, &ThirdPersonCamera::setZoomSpeed)
        .min(0.0f)
        .property("shoulderOffset", &ThirdPersonCamera::shoulderOffset, &ThirdPersonCamera::setShoulderOffset)
        .property("recenterDelay", &ThirdPersonCamera::recenterDelay, &ThirdPersonCamera::setRecenterDelay)
        .min(0.0f)
        .property("recenterTime", &ThirdPersonCamera::recenterTime, &ThirdPersonCamera::setRecenterTime)
        .min(0.0f)
        .property("collisionRadius", &ThirdPersonCamera::collisionRadius, &ThirdPersonCamera::setCollisionRadius)
        .min(0.0f)
        .property(
            "collisionMask",
            &ThirdPersonCamera::collisionMask,
            &ThirdPersonCamera::setCollisionMask,
            PropertyHint::Layers
        )
        .property("collisionRecovery", &ThirdPersonCamera::collisionRecovery, &ThirdPersonCamera::setCollisionRecovery)
        .min(0.0f)
        .method("currentDistance", &ThirdPersonCamera::currentDistance);

    registry.registerComponent<CameraDirector>()
        .category(std::string(categories::kCameras))
        .guide(std::string(guides::kCameras))
        .requiresNode<Camera3D>()
        .property("defaultBlend", &CameraDirector::defaultBlend, &CameraDirector::setDefaultBlend)
        .method("activeRig", &CameraDirector::activeRig)
        .method("isBlending", &CameraDirector::isBlending)
        .method("cut", &CameraDirector::cut)
        .event("onRigChanged", &CameraDirector::onRigChanged, {"previous", "current"});
}

} // namespace yqlora
