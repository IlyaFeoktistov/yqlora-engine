#include "yqlora/animation/AnimationTypes.hpp"

#include "yqlora/animation/AnimationPlayer.hpp"
#include "yqlora/animation/CharacterAnimator.hpp"
#include "yqlora/animation/InverseKinematics.hpp"
#include "yqlora/animation/Ragdoll.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <string>

namespace yqlora {

void registerAnimationTypes(TypeRegistry& registry)
{
    registry.registerSystem<AnimationSystem>();
    registry.registerComponent<AnimationPlayer>()
        .category(std::string(categories::kAnimation))
        .guide(std::string(guides::kAnimation))
        .property("animations", &AnimationPlayer::animations)
        .property("autoplay", &AnimationPlayer::autoplay)
        .property("speed", &AnimationPlayer::speed)
        .property("root", &AnimationPlayer::root)
        .property("unscaled", &AnimationPlayer::unscaled)
        .property("layers", &AnimationPlayer::layers)
        .event("onFinished", &AnimationPlayer::onFinished)
        .method("play", &AnimationPlayer::play, {{"animation"}})
        .method("crossFade", &AnimationPlayer::crossFade, {{"animation"}, {"seconds"}})
        .method("playLayer", &AnimationPlayer::playLayer, {{"layer"}, {"animation"}, {"seconds"}})
        .method("stopLayer", &AnimationPlayer::stopLayer, {{"layer"}, {"seconds"}})
        .method("setLayerWeight", &AnimationPlayer::setLayerWeight, {{"layer"}, {"weight"}})
        .method("stop", &AnimationPlayer::stop)
        .method("pause", &AnimationPlayer::pause)
        .method("resume", &AnimationPlayer::resume)
        .method("seek", &AnimationPlayer::seek, {{"seconds"}})
        .method("time", &AnimationPlayer::time)
        .method("length", static_cast<float (AnimationPlayer::*)() const>(&AnimationPlayer::length))
        .method(
            "lengthOf",
            static_cast<float (AnimationPlayer::*)(const Ref<AnimationData>&) const>(&AnimationPlayer::length),
            {{"animation"}}
        )
        .method("isPlaying", &AnimationPlayer::isPlaying)
        .method("isPaused", &AnimationPlayer::isPaused)
        .method("current", &AnimationPlayer::current);
    // После системы анимации: IK поправляет позу, которую она дала.
    registry.registerSystem<IkSystem>();
    registry.registerComponent<TwoBoneIK>()
        .category(std::string(categories::kAnimation))
        .guide(std::string(guides::kCharacterIk))
        .property("end", &TwoBoneIK::end)
        .property("target", &TwoBoneIK::target)
        .property("pole", &TwoBoneIK::pole)
        .property("alignEnd", &TwoBoneIK::alignEnd)
        .property("weight", &TwoBoneIK::weight)
        .range(0.0f, 1.0f);
    registry.registerComponent<ChainIK>()
        .category(std::string(categories::kAnimation))
        .guide(std::string(guides::kCharacterIk))
        .property("bones", &ChainIK::bones)
        .property("target", &ChainIK::target)
        .property("maxBend", &ChainIK::maxBend, PropertyHint::Angle)
        .range(0.0f, kNoBendLimit)
        .property("iterations", &ChainIK::iterations)
        .range(1.0f, 64.0f)
        .property("weight", &ChainIK::weight)
        .range(0.0f, 1.0f);
    registry.registerComponent<FootIK>()
        .category(std::string(categories::kAnimation))
        .guide(std::string(guides::kCharacterIk))
        .requiresNode<Node3D>()
        .property("leftFoot", &FootIK::leftFoot)
        .property("rightFoot", &FootIK::rightFoot)
        .property("hips", &FootIK::hips)
        .property("layers", &FootIK::layers, PropertyHint::Layers)
        .property("rayHeight", &FootIK::rayHeight)
        .min(0.0f)
        .property("maxDrop", &FootIK::maxDrop)
        .min(0.0f)
        .property("smoothing", &FootIK::smoothing)
        .min(0.0f)
        .property("lookAhead", &FootIK::lookAhead)
        .min(0.0f)
        .property("alignToSlope", &FootIK::alignToSlope)
        .property("weight", &FootIK::weight)
        .range(0.0f, 1.0f);
    registry.registerComponent<LookAtIK>()
        .category(std::string(categories::kAnimation))
        .guide(std::string(guides::kCharacterIk))
        .property("bones", &LookAtIK::bones)
        .property("target", &LookAtIK::target)
        .property("forward", &LookAtIK::forward)
        .property("maxAngle", &LookAtIK::maxAngle, PropertyHint::Angle)
        .range(0.0f, 180.0f)
        .property("weight", &LookAtIK::weight)
        .range(0.0f, 1.0f);
    registry.registerComponent<AimIK>()
        .category(std::string(categories::kAnimation))
        .guide(std::string(guides::kCharacterIk))
        .property("bones", &AimIK::bones)
        .property("pointer", &AimIK::pointer)
        .property("target", &AimIK::target)
        .property("maxAngle", &AimIK::maxAngle, PropertyHint::Angle)
        .range(0.0f, 180.0f)
        .property("weight", &AimIK::weight)
        .range(0.0f, 1.0f);
    // После IK: тела рэгдолла тянутся к позе, которую дали анимация и IK.
    registry.registerSystem<RagdollSystem>();
    registry.registerComponent<Ragdoll>()
        .category(std::string(categories::kAnimation))
        .guide(std::string(guides::kCharacterIk))
        .requiresNode<Node3D>()
        .property("mode", &Ragdoll::mode, &Ragdoll::setMode)
        .property("parts", &Ragdoll::parts, &Ragdoll::setParts)
        .property("stiffness", &Ragdoll::stiffness, &Ragdoll::setStiffness)
        .min(0.0f)
        .property("damping", &Ragdoll::damping, &Ragdoll::setDamping)
        .min(0.0f)
        .property("maxTorque", &Ragdoll::maxTorque, &Ragdoll::setMaxTorque)
        .min(0.0f)
        .property("material", &Ragdoll::material, &Ragdoll::setMaterial)
        .event("onCollisionEnter", &Ragdoll::onCollisionEnter, {"collision"})
        .event("onCollisionStay", &Ragdoll::onCollisionStay, {"collision"})
        .event("onCollisionExit", &Ragdoll::onCollisionExit, {"collision"})
        .method("partOf", &Ragdoll::partOf, {{"bone"}})
        .method("addImpulse", &Ragdoll::addImpulse, {{"index"}, {"impulse"}, {"point"}})
        .method("partPosition", &Ragdoll::partPosition, {{"index"}})
        .method("partVelocity", &Ragdoll::partVelocity, {{"index"}});
    registry.registerComponent<CharacterAnimator>()
        .category(std::string(categories::kAnimation))
        .guide(std::string(guides::kAnimation))
        .requiresNode<Node3D>()
        .property("idle", &CharacterAnimator::idle)
        .property("walk", &CharacterAnimator::walk)
        .property("run", &CharacterAnimator::run)
        .property("crouch", &CharacterAnimator::crouch)
        .property("crouchWalk", &CharacterAnimator::crouchWalk)
        .property("jump", &CharacterAnimator::jump)
        .property("walkSpeed", &CharacterAnimator::walkSpeed)
        .min(0.01f)
        .property("runSpeed", &CharacterAnimator::runSpeed)
        .min(0.01f)
        .property("crouchSpeed", &CharacterAnimator::crouchSpeed)
        .min(0.01f)
        .property("fade", &CharacterAnimator::fade)
        .min(0.0f)
        .property("player", &CharacterAnimator::player)
        .method("current", &CharacterAnimator::current);
}

} // namespace yqlora
