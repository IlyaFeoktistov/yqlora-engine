#include "yqlora/audio/FootstepSounds.hpp"

#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/physics/Collider.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Луч к земле начинается выше узла: узел у ног стоит на самой земле, и луч
// из её поверхности её бы не увидел.
constexpr float kGroundRayLift = 0.5f;
// Наименьший шаг, м: при нуле звук шёл бы каждый кадр.
constexpr float kMinStride = 0.05f;
constexpr Vec3 kDown{0.0f, -1.0f, 0.0f};
constexpr Vec3 kUp{0.0f, 1.0f, 0.0f};

} // namespace

void FootstepSounds::setVolume(float volume)
{
    m_volume = std::clamp(volume, 0.0f, 1.0f);
}

void FootstepSounds::setLandingVolume(float volume)
{
    m_landingVolume = std::clamp(volume, 0.0f, 1.0f);
}

void FootstepSounds::setStride(float stride)
{
    m_stride = std::max(stride, kMinStride);
}

void FootstepSounds::setPitchVariation(float variation)
{
    m_pitchVariation = std::clamp(variation, 0.0f, 1.0f);
}

void FootstepSounds::setGroundDistance(float distance)
{
    m_groundDistance = std::max(distance, 0.0f);
}

void FootstepSounds::setSpatialSound(const SpatialSound& spatial)
{
    m_spatial = clamped(spatial);
}

bool FootstepSounds::step()
{
    return play(m_volume);
}

void FootstepSounds::onEnable()
{
    m_chooser = ClipChooser(owner()->id());
    m_lastPosition.reset();
    m_walked = 0.0f;
    m_airSeconds = 0.0f;
}

void FootstepSounds::onUpdate(float deltaSeconds)
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!node) {
        return;
    }
    const Vec3 position = node->worldPosition();
    const auto* controller = owner()->getComponent<CharacterController>();
    const bool grounded = controller ? controller->isGrounded() : findGround().has_value();
    if (grounded && !m_grounded && m_airSeconds >= kMinFallSeconds) {
        play(m_landingVolume);
        m_walked = 0.0f;
    }
    if (grounded && m_lastPosition) {
        Vec3 moved = position - *m_lastPosition;
        // Платформа везёт стоящего: это не шаги.
        if (controller) {
            moved -= controller->groundVelocity() * deltaSeconds;
        }
        moved.y = 0.0f;
        m_walked += glm::length(moved);
        // Не больше шага за кадр: телепорт не сыплет звуками.
        if (m_walked >= m_stride) {
            play(m_volume);
            m_walked = std::fmod(m_walked, m_stride);
        }
    }
    m_airSeconds = grounded ? 0.0f : m_airSeconds + deltaSeconds;
    m_grounded = grounded;
    m_lastPosition = position;
}

std::optional<FootstepSounds::Ground> FootstepSounds::findGround() const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    Scene* scene = owner()->scene();
    PhysicsWorld* physics = scene ? scene->system<PhysicsWorld>() : nullptr;
    if (!node || !physics) {
        return std::nullopt;
    }
    const QueryFilter filter{.mask = m_groundLayers, .includeTriggers = false, .ignore = NodeRef{owner()->id()}};
    const auto hit = physics->raycast(
        node->worldPosition() + kUp * kGroundRayLift,
        kDown,
        kGroundRayLift + m_groundDistance,
        filter
    );
    if (!hit) {
        return std::nullopt;
    }
    const PhysicsSettings& settings = physicsSettingsOf(scene->services());

    return Ground{.point = hit->point, .material = colliderMaterial(settings, scene->find(hit->collider))};
}

bool FootstepSounds::play(float volume)
{
    AudioWorld* world = audioWorldOf(*this);
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!world || !node) {
        return false;
    }
    const PhysicsSettings& settings = physicsSettingsOf(owner()->scene()->services());
    const std::optional<Ground> ground = findGround();
    const ResourceId material = ground ? ground->material : settings.materialFor({});
    const Ref<AudioClipAsset> clip = m_chooser.pick(clipsForSurface(m_surfaces, m_clips, material, settings));
    if (clip.id == 0) {
        return false;
    }
    const float pitch = 1.0f + m_chooser.range(-m_pitchVariation, m_pitchVariation);
    const Vec3 point = ground ? ground->point : node->worldPosition();
    if (!world->playOneShot(clip, point, m_bus, volume, m_spatial, pitch)) {
        return false;
    }
    m_lastClip = clip;
    m_lastVolume = volume;

    return true;
}

} // namespace yqlora
