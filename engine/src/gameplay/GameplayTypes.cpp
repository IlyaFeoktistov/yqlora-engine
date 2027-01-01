#include "yqlora/gameplay/GameplayTypes.hpp"

#include "yqlora/gameplay/Checkpoint.hpp"
#include "yqlora/gameplay/DamageZone.hpp"
#include "yqlora/gameplay/Health.hpp"
#include "yqlora/gameplay/Interactable.hpp"
#include "yqlora/gameplay/Interactor.hpp"
#include "yqlora/gameplay/KillZone.hpp"
#include "yqlora/gameplay/Oscillator.hpp"
#include "yqlora/gameplay/PathMover.hpp"
#include "yqlora/gameplay/Pickup.hpp"
#include "yqlora/gameplay/PlayerController.hpp"
#include "yqlora/gameplay/Respawner.hpp"
#include "yqlora/gameplay/Rotator.hpp"
#include "yqlora/gameplay/VehicleController.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/splines/Spline.hpp"

namespace yqlora {

void registerGameplayTypes(TypeRegistry& registry)
{
    registry.registerComponent<VehicleController>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .requiresNode<Node3D>()
        .requiresComponent<Vehicle>()
        .property("inputEnabled", &VehicleController::inputEnabled, &VehicleController::setInputEnabled)
        .property("steerRate", &VehicleController::steerRate, &VehicleController::setSteerRate)
        .min(0.0f)
        .property("highSpeed", &VehicleController::highSpeed, &VehicleController::setHighSpeed)
        .min(0.0f)
        .property("highSpeedSteer", &VehicleController::highSpeedSteer, &VehicleController::setHighSpeedSteer)
        .range(0.0f, 1.0f)
        .property(
            "throttleAction",
            &VehicleController::throttleAction,
            &VehicleController::setThrottleAction,
            PropertyHint::InputActionName
        )
        .property(
            "brakeAction",
            &VehicleController::brakeAction,
            &VehicleController::setBrakeAction,
            PropertyHint::InputActionName
        )
        .property(
            "steerAction",
            &VehicleController::steerAction,
            &VehicleController::setSteerAction,
            PropertyHint::InputActionName
        )
        .property(
            "handbrakeAction",
            &VehicleController::handbrakeAction,
            &VehicleController::setHandbrakeAction,
            PropertyHint::InputActionName
        )
        .property(
            "recoverAction",
            &VehicleController::recoverAction,
            &VehicleController::setRecoverAction,
            PropertyHint::InputActionName
        );

    registry.registerComponent<PlayerController>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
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
        .property("clickToMove", &PlayerController::clickToMove, &PlayerController::setClickToMove)
        .property(
            "clickAction",
            &PlayerController::clickAction,
            &PlayerController::setClickAction,
            PropertyHint::InputActionName
        )
        .property("clickMarker", &PlayerController::clickMarker, &PlayerController::setClickMarker)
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
        .method("moveTo", &PlayerController::moveTo, {{"point"}})
        .method("moveToScreenPoint", &PlayerController::moveToScreenPoint, {{"point"}})
        .method("setSprinting", &PlayerController::setSprinting, {{"sprinting"}})
        .method("setCrouching", &PlayerController::setCrouching, {{"crouching"}})
        .method("velocity", &PlayerController::velocity)
        .method("setVelocity", &PlayerController::setVelocity, {{"velocity"}})
        .method("isSprinting", &PlayerController::isSprinting)
        .method("isCrouching", &PlayerController::isCrouching)
        .event("onJumped", &PlayerController::onJumped)
        .event("onLanded", &PlayerController::onLanded, {"fallSpeed"})
        .event("onCrouchChanged", &PlayerController::onCrouchChanged, {"crouching"});

    registry.registerComponent<PathMover>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .requiresNode<Node3D>()
        .property("points", &PathMover::points, &PathMover::setPoints)
        .property("spline", &PathMover::spline, &PathMover::setSpline)
        .property("mode", &PathMover::mode, &PathMover::setMode)
        .property("timing", &PathMover::timing, &PathMover::setTiming)
        .property("speed", &PathMover::speed, &PathMover::setSpeed)
        .min(0.0f)
        .shownWhen("timing", {"Speed"})
        .property("segmentSeconds", &PathMover::segmentSeconds, &PathMover::setSegmentSeconds)
        .min(0.0f)
        .shownWhen("timing", {"Duration"})
        .property("wait", &PathMover::wait, &PathMover::setWait)
        .min(0.0f)
        .property("easing", &PathMover::easing, &PathMover::setEasing)
        .property("rotate", &PathMover::rotate, &PathMover::setRotate)
        .property("autostart", &PathMover::autostart, &PathMover::setAutostart)
        .method("play", &PathMover::play)
        .method("stop", &PathMover::stop)
        .method("toggle", &PathMover::toggle)
        .method("goTo", &PathMover::goTo, {{"index"}})
        .method("isMoving", &PathMover::isMoving)
        .method("currentPoint", &PathMover::currentPoint)
        .event("onArrived", &PathMover::onArrived, {"index"})
        .event("onStarted", &PathMover::onStarted);

    registry.registerComponent<Rotator>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .requiresNode<Node3D>()
        .property("axis", &Rotator::axis, &Rotator::setAxis)
        .property("space", &Rotator::space, &Rotator::setSpace)
        .property("speed", &Rotator::speed, &Rotator::setSpeed, PropertyHint::Angle);

    registry.registerComponent<Oscillator>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .requiresNode<Node3D>()
        .property("positionAmplitude", &Oscillator::positionAmplitude, &Oscillator::setPositionAmplitude)
        .property("rotationAmplitude", &Oscillator::rotationAmplitude, &Oscillator::setRotationAmplitude)
        .property("period", &Oscillator::period, &Oscillator::setPeriod)
        .min(0.0f)
        .property("phase", &Oscillator::phase, &Oscillator::setPhase)
        .range(0.0f, 1.0f);

    registry.registerComponent<Health>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .property("maxHealth", &Health::maxHealth, &Health::setMaxHealth)
        .min(0.0f)
        .property("health", &Health::health, &Health::setHealth)
        .min(0.0f)
        .property("invulnerableTime", &Health::invulnerableTime, &Health::setInvulnerableTime)
        .min(0.0f)
        .property("regenPerSecond", &Health::regenPerSecond, &Health::setRegenPerSecond)
        .min(0.0f)
        .property("regenDelay", &Health::regenDelay, &Health::setRegenDelay)
        .min(0.0f)
        .property("destroyOnDeath", &Health::destroyOnDeath, &Health::setDestroyOnDeath)
        .method("damage", &Health::damage, {{"amount"}, {"source"}})
        .method("heal", &Health::heal, {{"amount"}})
        .method("kill", &Health::kill)
        .method("revive", &Health::revive)
        .method("isDead", &Health::isDead)
        .event("onDamaged", &Health::onDamaged, {"amount", "source"})
        .event("onHealed", &Health::onHealed, {"amount"})
        .event("onDied", &Health::onDied)
        .event("onRevived", &Health::onRevived);

    registry.registerComponent<DamageZone>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .property("damageOnEnter", &DamageZone::damageOnEnter, &DamageZone::setDamageOnEnter)
        .min(0.0f)
        .property("damagePerSecond", &DamageZone::damagePerSecond, &DamageZone::setDamagePerSecond)
        .min(0.0f)
        .property("layers", &DamageZone::layers, &DamageZone::setLayers, PropertyHint::Layers);

    registry.registerComponent<KillZone>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay));

    registry.registerComponent<Respawner>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .requiresNode<Node3D>()
        .property("spawnPoint", &Respawner::spawnPoint, &Respawner::setSpawnPoint)
        .property("delay", &Respawner::delay, &Respawner::setDelay)
        .min(0.0f)
        .method("respawn", &Respawner::respawn)
        .method("setCheckpoint", &Respawner::setCheckpoint, {{"node"}})
        .method("checkpoint", &Respawner::checkpoint)
        .method("isWaiting", &Respawner::isWaiting)
        .event("onRespawned", &Respawner::onRespawned);

    registry.registerComponent<Checkpoint>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .property("once", &Checkpoint::once, &Checkpoint::setOnce)
        .method("isReached", &Checkpoint::isReached)
        .event("onReached", &Checkpoint::onReached, {"node"});

    registry.registerComponent<Pickup>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .property("item", &Pickup::item, &Pickup::setItem)
        .property("amount", &Pickup::amount, &Pickup::setAmount)
        .min(0.0f)
        .property("pickerGroup", &Pickup::pickerGroup, &Pickup::setPickerGroup)
        .property("destroyOnPick", &Pickup::destroyOnPick, &Pickup::setDestroyOnPick)
        .method("isPicked", &Pickup::isPicked)
        .event("onPicked", &Pickup::onPicked, {"picker", "item", "amount"});

    registry.registerComponent<Interactable>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .property("prompt", &Interactable::prompt, &Interactable::setPrompt)
        .property("holdTime", &Interactable::holdTime, &Interactable::setHoldTime)
        .min(0.0f)
        .method("interact", &Interactable::interact, {{"interactor"}})
        .method("isFocused", &Interactable::isFocused)
        .method("holdProgress", &Interactable::holdProgress)
        .event("onInteract", &Interactable::onInteract, {"interactor"})
        .event("onFocused", &Interactable::onFocused)
        .event("onUnfocused", &Interactable::onUnfocused)
        .event("onHoldProgress", &Interactable::onHoldProgress, {"progress"});

    registry.registerComponent<Interactor>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .requiresNode<Node3D>()
        .property("inputEnabled", &Interactor::inputEnabled, &Interactor::setInputEnabled)
        .property("mode", &Interactor::mode, &Interactor::setMode)
        .property("distance", &Interactor::distance, &Interactor::setDistance)
        .min(0.0f)
        .property("coneAngle", &Interactor::coneAngle, &Interactor::setConeAngle, PropertyHint::Angle)
        .range(0.0f, 180.0f)
        .shownWhen("mode", {"Nearby"})
        .property("camera", &Interactor::camera, &Interactor::setCamera)
        .shownWhen("mode", {"Look", "Ahead"})
        .property("layers", &Interactor::layers, &Interactor::setLayers, PropertyHint::Layers)
        .property(
            "interactAction",
            &Interactor::interactAction,
            &Interactor::setInteractAction,
            PropertyHint::InputActionName
        )
        .method("current", &Interactor::current)
        .method("interact", &Interactor::interact)
        .event("onFocusChanged", &Interactor::onFocusChanged, {"item"});
}

} // namespace yqlora
