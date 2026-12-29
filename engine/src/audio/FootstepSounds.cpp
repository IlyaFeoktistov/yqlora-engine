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
// Стопа поднята, когда выше самой низкой на столько, и опущена - когда
// вернулась ближе этого, м: разрыв не даёт дрожи стопы звучать шагами.
constexpr float kFootLift = 0.04f;
constexpr float kFootContact = 0.02f;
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

void FootstepSounds::setFeet(std::vector<NodeRef> feet)
{
    m_feet = std::move(feet);
    m_footStates.assign(m_feet.size(), Foot{});
}

bool FootstepSounds::step()
{
    return play(m_volume);
}

void FootstepSounds::onEnable()
{
    m_footStates.assign(m_feet.size(), Foot{});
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
    if (!m_feet.empty()) {
        stepByFeet(grounded);
    } else if (grounded && m_lastPosition) {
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

void FootstepSounds::stepByFeet(bool grounded)
{
    Scene* scene = owner()->scene();
    m_footStates.resize(m_feet.size());
    for (std::size_t i = 0; i < m_feet.size(); ++i) {
        Foot& state = m_footStates[i];
        const auto* foot = scene ? scene->find<Node3D>(m_feet[i]) : nullptr;
        if (!foot || !grounded) {
            state.lifted = false;
            continue;
        }
        const Vec3 position = foot->worldPosition();
        const std::optional<Ground> ground = findGround(position);
        if (!ground) {
            continue;
        }
        const float height = position.y - ground->point.y;
        state.lowest = state.lowest ? std::min(*state.lowest, height) : height;
        if (!state.lifted && height > *state.lowest + kFootLift) {
            state.lifted = true;
        } else if (state.lifted && height < *state.lowest + kFootContact) {
            state.lifted = false;
            play(m_volume, ground);
        }
    }
}

std::optional<FootstepSounds::Ground> FootstepSounds::findGround() const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!node) {
        return std::nullopt;
    }

    return findGround(node->worldPosition());
}

std::optional<FootstepSounds::Ground> FootstepSounds::findGround(const Vec3& from) const
{
    Scene* scene = owner()->scene();
    PhysicsWorld* physics = scene ? scene->system<PhysicsWorld>() : nullptr;
    if (!physics) {
        return std::nullopt;
    }
    const QueryFilter filter{.mask = m_groundLayers, .includeTriggers = false, .ignore = NodeRef{owner()->id()}};
    const auto hit = physics->raycast(from + kUp * kGroundRayLift, kDown, kGroundRayLift + m_groundDistance, filter);
    if (!hit) {
        return std::nullopt;
    }
    const PhysicsSettings& settings = physicsSettingsOf(scene->services());

    return Ground{.point = hit->point, .material = colliderMaterial(settings, scene->find(hit->collider), hit->point)};
}

bool FootstepSounds::play(float volume)
{
    return play(volume, findGround());
}

bool FootstepSounds::play(float volume, const std::optional<Ground>& ground)
{
    AudioWorld* world = audioWorldOf(*this);
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!world || !node) {
        return false;
    }
    const PhysicsSettings& settings = physicsSettingsOf(owner()->scene()->services());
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
