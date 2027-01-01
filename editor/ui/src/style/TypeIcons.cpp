#include "yqlora/editor/ui/style/TypeIcons.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"

#include "yqlora/ai/BehaviorAgent.hpp"
#include "yqlora/ai/Perceivable.hpp"
#include "yqlora/ai/Perception.hpp"
#include "yqlora/animation/AnimationPlayer.hpp"
#include "yqlora/animation/CharacterAnimator.hpp"
#include "yqlora/animation/InverseKinematics.hpp"
#include "yqlora/animation/Ragdoll.hpp"
#include "yqlora/audio/AcousticProbes.hpp"
#include "yqlora/audio/AmbientZone.hpp"
#include "yqlora/audio/AudioListener.hpp"
#include "yqlora/audio/AudioSource.hpp"
#include "yqlora/audio/FootstepSounds.hpp"
#include "yqlora/audio/ImpactSound.hpp"
#include "yqlora/audio/ReverbZone.hpp"
#include "yqlora/blockout/BlockoutShape.hpp"
#include "yqlora/camera/CameraDirector.hpp"
#include "yqlora/camera/FirstPersonCamera.hpp"
#include "yqlora/camera/FlyCamera.hpp"
#include "yqlora/camera/FollowCamera.hpp"
#include "yqlora/camera/StaticCamera.hpp"
#include "yqlora/camera/ThirdPersonCamera.hpp"
#include "yqlora/foliage/Foliage.hpp"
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
#include "yqlora/input/InputContext.hpp"
#include "yqlora/navigation/NavigationAgent.hpp"
#include "yqlora/navigation/NavigationLink3D.hpp"
#include "yqlora/navigation/NavigationObstacle.hpp"
#include "yqlora/navigation/NavigationRegion3D.hpp"
#include "yqlora/navigation/NavigationSurface.hpp"
#include "yqlora/particles/ParticleEmitter.hpp"
#include "yqlora/physics/BoxCollider.hpp"
#include "yqlora/physics/CapsuleCollider.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/physics/Cloth.hpp"
#include "yqlora/physics/ConvexCollider.hpp"
#include "yqlora/physics/CylinderCollider.hpp"
#include "yqlora/physics/Joint.hpp"
#include "yqlora/physics/MeshCollider.hpp"
#include "yqlora/physics/PhysicsChain.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/physics/Rope.hpp"
#include "yqlora/physics/SphereCollider.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/Decal.hpp"
#include "yqlora/render/DirectionalLight3D.hpp"
#include "yqlora/render/Environment.hpp"
#include "yqlora/render/FogVolume.hpp"
#include "yqlora/render/GiVolume.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/MeshSkin.hpp"
#include "yqlora/render/PointLight3D.hpp"
#include "yqlora/render/PostProcessVolume.hpp"
#include "yqlora/render/SpotLight3D.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/PrefabPool.hpp"
#include "yqlora/scene/Timer.hpp"
#include "yqlora/scripting/Script.hpp"
#include "yqlora/splines/Spline.hpp"
#include "yqlora/splines/SplineMesh.hpp"
#include "yqlora/splines/SplineScatter.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/ui/BoxContainer.hpp"
#include "yqlora/ui/Button.hpp"
#include "yqlora/ui/Center.hpp"
#include "yqlora/ui/CheckBox.hpp"
#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/Dialog.hpp"
#include "yqlora/ui/Dropdown.hpp"
#include "yqlora/ui/Grid.hpp"
#include "yqlora/ui/Image.hpp"
#include "yqlora/ui/InteractionPrompt.hpp"
#include "yqlora/ui/Label.hpp"
#include "yqlora/ui/LineEdit.hpp"
#include "yqlora/ui/Margin.hpp"
#include "yqlora/ui/MenuActions.hpp"
#include "yqlora/ui/Panel.hpp"
#include "yqlora/ui/ProgressBar.hpp"
#include "yqlora/ui/Scroll.hpp"
#include "yqlora/ui/SettingsMenu.hpp"
#include "yqlora/ui/Slider.hpp"
#include "yqlora/ui/Tabs.hpp"
#include "yqlora/ui/UiCanvas.hpp"
#include "yqlora/ui/UiScreen.hpp"
#include "yqlora/ui/UiScreens.hpp"
#include "yqlora/wind/WindZone.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace yqlora::editor {

namespace {

using IconRow = std::pair<std::string_view, const char*>;

const IconRow kIcons[] = {
    {Node::staticTypeName(), icons::kNode},
    {Node3D::staticTypeName(), icons::kNode3D},
    {Camera3D::staticTypeName(), icons::kCamera3D},
    {DirectionalLight3D::staticTypeName(), icons::kDirectionalLight3D},
    {PointLight3D::staticTypeName(), icons::kPointLight3D},
    {SpotLight3D::staticTypeName(), icons::kSpotLight3D},
    {Environment::staticTypeName(), icons::kEnvironment},
    {Component::staticTypeName(), icons::kComponent},
    {Timer::staticTypeName(), icons::kTimer},
    {PrefabPool::staticTypeName(), icons::kPrefabPool},
    {MeshRenderer::staticTypeName(), icons::kMeshRenderer},
    {RigidBody::staticTypeName(), icons::kRigidBody},
    {Collider::staticTypeName(), icons::kCollider},
    {BoxCollider::staticTypeName(), icons::kBoxCollider},
    {SphereCollider::staticTypeName(), icons::kSphereCollider},
    {CapsuleCollider::staticTypeName(), icons::kCapsuleCollider},
    {CylinderCollider::staticTypeName(), icons::kCylinderCollider},
    {ConvexCollider::staticTypeName(), icons::kConvexCollider},
    {MeshCollider::staticTypeName(), icons::kMeshCollider},
    {CharacterController::staticTypeName(), icons::kCharacter},
    {Joint::staticTypeName(), icons::kJoint},
    {FixedJoint::staticTypeName(), icons::kFixedJoint},
    {HingeJoint::staticTypeName(), icons::kHingeJoint},
    {SliderJoint::staticTypeName(), icons::kSliderJoint},
    {DistanceJoint::staticTypeName(), icons::kDistanceJoint},
    {ConeJoint::staticTypeName(), icons::kConeJoint},
    {PhysicsChain::staticTypeName(), icons::kPhysicsChain},
    {Cloth::staticTypeName(), icons::kCloth},
    {Rope::staticTypeName(), icons::kRope},
    {Vehicle::staticTypeName(), icons::kVehicle},
    {VehicleWheel::staticTypeName(), icons::kVehicleWheel},
    {VehicleController::staticTypeName(), icons::kVehicleController},
    {Script::staticTypeName(), icons::kScript},
    {CameraRig::staticTypeName(), icons::kCameraRig},
    {StaticCamera::staticTypeName(), icons::kStaticCamera},
    {FollowCamera::staticTypeName(), icons::kFollowCamera},
    {FirstPersonCamera::staticTypeName(), icons::kFirstPersonCamera},
    {FlyCamera::staticTypeName(), icons::kFlyCamera},
    {ThirdPersonCamera::staticTypeName(), icons::kThirdPersonCamera},
    {PlayerController::staticTypeName(), icons::kPlayerController},
    {PathMover::staticTypeName(), icons::kPathMover},
    {Rotator::staticTypeName(), icons::kRotator},
    {Oscillator::staticTypeName(), icons::kOscillator},
    {ParticleEmitter::staticTypeName(), icons::kParticleEmitter},
    {AnimationPlayer::staticTypeName(), icons::kAnimationPlayer},
    {MeshSkin::staticTypeName(), icons::kMeshSkin},
    {CharacterAnimator::staticTypeName(), icons::kCharacterAnimator},
    {TwoBoneIK::staticTypeName(), icons::kTwoBoneIK},
    {LookAtIK::staticTypeName(), icons::kLookAtIK},
    {AimIK::staticTypeName(), icons::kAimIK},
    {ChainIK::staticTypeName(), icons::kChainIK},
    {FootIK::staticTypeName(), icons::kFootIK},
    {NavigationRegion3D::staticTypeName(), icons::kNavigationRegion},
    {NavigationAgent::staticTypeName(), icons::kNavigationAgent},
    {NavigationSurface::staticTypeName(), icons::kNavigationSurface},
    {NavigationLink3D::staticTypeName(), icons::kNavigationLink},
    {NavigationObstacle::staticTypeName(), icons::kNavigationObstacle},
    {BehaviorAgent::staticTypeName(), icons::kBehaviorAgent},
    {Perception::staticTypeName(), icons::kPerception},
    {Perceivable::staticTypeName(), icons::kPerceivable},
    {Ragdoll::staticTypeName(), icons::kRagdoll},
    {AudioSource::staticTypeName(), icons::kAudioSource},
    {AudioListener::staticTypeName(), icons::kAudioListener},
    {ReverbZone::staticTypeName(), icons::kReverbZone},
    {PostProcessVolume::staticTypeName(), icons::kPostProcessVolume},
    {FogVolume::staticTypeName(), icons::kFogVolume},
    {WindZone::staticTypeName(), icons::kWindZone},
    {GiVolume::staticTypeName(), icons::kGiVolume},
    {Decal::staticTypeName(), icons::kDecal},
    {Terrain::staticTypeName(), icons::kTerrainFile},
    {Foliage::staticTypeName(), icons::kFoliage},
    {Spline::staticTypeName(), icons::kSpline},
    {SplineMesh::staticTypeName(), icons::kMesh},
    {SplineScatter::staticTypeName(), icons::kPrefab},
    {AmbientZone::staticTypeName(), icons::kAmbientZone},
    {AcousticProbes::staticTypeName(), icons::kAcousticProbes},
    {ImpactSound::staticTypeName(), icons::kImpactSound},
    {FootstepSounds::staticTypeName(), icons::kFootstepSounds},
    {InputContext::staticTypeName(), icons::kInputContext},
    {Health::staticTypeName(), icons::kHealth},
    {DamageZone::staticTypeName(), icons::kDamageZone},
    {KillZone::staticTypeName(), icons::kKillZone},
    {Respawner::staticTypeName(), icons::kRespawner},
    {Checkpoint::staticTypeName(), icons::kCheckpoint},
    {Pickup::staticTypeName(), icons::kPickup},
    {Interactor::staticTypeName(), icons::kInteractor},
    {Interactable::staticTypeName(), icons::kInteractable},
    {BlockoutShape::staticTypeName(), icons::kBlockoutShape},
    {CameraDirector::staticTypeName(), icons::kCameraDirector},
    {Control::staticTypeName(), icons::kControl},
    {UiCanvas::staticTypeName(), icons::kUiCanvas},
    {VBox::staticTypeName(), icons::kVBox},
    {HBox::staticTypeName(), icons::kHBox},
    {Grid::staticTypeName(), icons::kGrid},
    {Margin::staticTypeName(), icons::kMargin},
    {Center::staticTypeName(), icons::kCenter},
    {Panel::staticTypeName(), icons::kPanel},
    {Image::staticTypeName(), icons::kImage},
    {Label::staticTypeName(), icons::kLabel},
    {Button::staticTypeName(), icons::kButton},
    {CheckBox::staticTypeName(), icons::kCheckBox},
    {Slider::staticTypeName(), icons::kSlider},
    {ProgressBar::staticTypeName(), icons::kProgressBar},
    {LineEdit::staticTypeName(), icons::kLineEdit},
    {Scroll::staticTypeName(), icons::kScroll},
    {UiScreen::staticTypeName(), icons::kUiScreen},
    {UiScreens::staticTypeName(), icons::kUiScreens},
    {MenuActions::staticTypeName(), icons::kMenuActions},
    {SettingsMenu::staticTypeName(), icons::kSettingsMenu},
    {Dropdown::staticTypeName(), icons::kDropdown},
    {Tabs::staticTypeName(), icons::kTabs},
    {Dialog::staticTypeName(), icons::kDialog},
    {InteractionPrompt::staticTypeName(), icons::kInteractionPrompt},
};

const char* tableIcon(std::string_view type)
{
    const auto found = std::ranges::find(kIcons, type, &IconRow::first);

    return found != std::end(kIcons) ? found->second : nullptr;
}

} // namespace

const char* findTypeIcon(const TypeRegistry& registry, const TypeInfo& type)
{
    for (const TypeInfo* t : registry.chain(type)) {
        // Значок корня у наследника - не его значок, а значок по умолчанию.
        if (t->baseName().empty() && t != &type) {
            return nullptr;
        }
        if (const char* icon = tableIcon(t->name())) {
            return icon;
        }
    }

    return nullptr;
}

const char* typeIcon(const TypeRegistry& registry, const TypeInfo& type)
{
    if (const char* icon = findTypeIcon(registry, type)) {
        return icon;
    }

    return type.kind() == TypeKind::Component ? icons::kComponent : icons::kNode;
}

const char* typeIcon(std::string_view type)
{
    const char* icon = tableIcon(type);

    return icon ? icon : icons::kNode;
}

} // namespace yqlora::editor
