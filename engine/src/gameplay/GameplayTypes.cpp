#include "yqlora/gameplay/GameplayTypes.hpp"

#include "yqlora/gameplay/PlayerController.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"

namespace yqlora {

void registerGameplayTypes(TypeRegistry& registry)
{
    registry.registerComponent<PlayerController>()
        .category(std::string(categories::kGameplay))
        .requiresNode<Node3D>()
        .requiresComponent<CharacterController>()
        .property("inputEnabled", &PlayerController::inputEnabled, &PlayerController::setInputEnabled)
        .property("moveSpace", &PlayerController::moveSpace, &PlayerController::setMoveSpace)
        .property("camera", &PlayerController::camera, &PlayerController::setCamera)
        .property("walkSpeed", &PlayerController::walkSpeed, &PlayerController::setWalkSpeed)
        .min(0.0f)
        .property("sprintSpeed", &PlayerController::sprintSpeed, &PlayerController::setSprintSpeed)
        .min(0.0f)
        .property("crouchSpeed", &PlayerController::crouchSpeed, &PlayerController::setCrouchSpeed)
        .min(0.0f)
        .property("acceleration", &PlayerController::acceleration, &PlayerController::setAcceleration)
        .min(0.0f)
        .property("deceleration", &PlayerController::deceleration, &PlayerController::setDeceleration)
        .min(0.0f)
        .property("airControl", &PlayerController::airControl, &PlayerController::setAirControl)
        .range(0.0f, 1.0f)
        .property("jumpHeight", &PlayerController::jumpHeight, &PlayerController::setJumpHeight)
        .min(0.0f)
        .property("maxJumps", &PlayerController::maxJumps, &PlayerController::setMaxJumps)
        .min(0.0f)
        .property("coyoteTime", &PlayerController::coyoteTime, &PlayerController::setCoyoteTime)
        .min(0.0f)
        .property("jumpBuffer", &PlayerController::jumpBuffer, &PlayerController::setJumpBuffer)
        .min(0.0f)
        .property("jumpCut", &PlayerController::jumpCut, &PlayerController::setJumpCut)
        .range(0.0f, 1.0f)
        .property("gravityScale", &PlayerController::gravityScale, &PlayerController::setGravityScale)
        .property("maxFallSpeed", &PlayerController::maxFallSpeed, &PlayerController::setMaxFallSpeed)
        .min(0.0f)
        .property("sprintMode", &PlayerController::sprintMode, &PlayerController::setSprintMode)
        .property("crouchMode", &PlayerController::crouchMode, &PlayerController::setCrouchMode)
        .property("crouchHeight", &PlayerController::crouchHeight, &PlayerController::setCrouchHeight)
        .min(0.0f)
        .property("facing", &PlayerController::facing, &PlayerController::setFacing)
        .property("turnSpeed", &PlayerController::turnSpeed, &PlayerController::setTurnSpeed, PropertyHint::Angle)
        .min(0.0f)
        .property(
            "moveXAction",
            &PlayerController::moveXAction,
            &PlayerController::setMoveXAction,
            PropertyHint::InputActionName
        )
        .property(
            "moveYAction",
            &PlayerController::moveYAction,
            &PlayerController::setMoveYAction,
            PropertyHint::InputActionName
        )
        .property(
            "jumpAction",
            &PlayerController::jumpAction,
            &PlayerController::setJumpAction,
            PropertyHint::InputActionName
        )
        .property(
            "sprintAction",
            &PlayerController::sprintAction,
            &PlayerController::setSprintAction,
            PropertyHint::InputActionName
        )
        .property(
            "crouchAction",
            &PlayerController::crouchAction,
            &PlayerController::setCrouchAction,
            PropertyHint::InputActionName
        )
        .method("setMoveInput", &PlayerController::setMoveInput, {{"x"}, {"y"}})
        .method("jump", &PlayerController::jump)
        .method("setSprinting", &PlayerController::setSprinting, {{"sprinting"}})
        .method("setCrouching", &PlayerController::setCrouching, {{"crouching"}})
        .method("velocity", &PlayerController::velocity)
        .method("isSprinting", &PlayerController::isSprinting)
        .method("isCrouching", &PlayerController::isCrouching)
        .event("onJumped", &PlayerController::onJumped)
        .event("onLanded", &PlayerController::onLanded, {"fallSpeed"})
        .event("onCrouchChanged", &PlayerController::onCrouchChanged, {"crouching"});
}

} // namespace yqlora
