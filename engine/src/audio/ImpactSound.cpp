#include "yqlora/audio/ImpactSound.hpp"

#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/audio/Decibels.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/physics/Collider.hpp"
#include "yqlora/physics/Collision.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

void ImpactSound::setVolume(float volume)
{
    m_volume = std::clamp(volume, 0.0f, 1.0f);
}

void ImpactSound::setMinImpulse(float impulse)
{
    m_minImpulse = std::max(impulse, 0.0f);
    m_fullImpulse = std::max(m_fullImpulse, m_minImpulse);
}

void ImpactSound::setFullImpulse(float impulse)
{
    m_fullImpulse = std::max(impulse, m_minImpulse);
}

void ImpactSound::setPitchVariation(float variation)
{
    m_pitchVariation = std::clamp(variation, 0.0f, 1.0f);
}

void ImpactSound::setCooldown(float seconds)
{
    m_cooldown = std::max(seconds, 0.0f);
}

void ImpactSound::setSpatialSound(const SpatialSound& spatial)
{
    m_spatial = clamped(spatial);
}

bool ImpactSound::play(float impulse, const Vec3& point, Ref<PhysicsMaterialData> material)
{
    AudioWorld* world = audioWorldOf(*this);
    if (!world || impulse < m_minImpulse) {
        return false;
    }
    const PhysicsSettings& settings = physicsSettingsOf(owner()->scene()->services());
    const Ref<AudioClipAsset> clip = m_chooser.pick(
        clipsForSurface(m_surfaces, m_clips, settings.materialFor(material), settings)
    );
    if (clip.id == 0) {
        return false;
    }
    const float span = m_fullImpulse - m_minImpulse;
    const float strength = span > 0.0f ? std::clamp((impulse - m_minImpulse) / span, 0.0f, 1.0f) : 1.0f;
    const float volume = m_volume * decibelsToVolume(kQuietestImpactDecibels * (1.0f - strength));
    const float pitch = 1.0f + m_chooser.range(-m_pitchVariation, m_pitchVariation);
    if (!world->playOneShot(clip, point, m_bus, volume, m_spatial, pitch)) {
        return false;
    }
    m_lastClip = clip;
    m_lastVolume = volume;

    return true;
}

void ImpactSound::onEnable()
{
    // Своё зерно у каждого узла: два одинаковых ящика не звучат в такт.
    m_chooser = ClipChooser(owner()->id());
    auto* body = owner()->getComponent<RigidBody>();
    if (body) {
        m_connection = body->onCollisionEnter.connect(*this, [this](const Collision& collision) {
            hit(collision);
        });
    }
}

void ImpactSound::onDisable()
{
    m_connection.disconnect();
}

void ImpactSound::onUpdate(float deltaSeconds)
{
    m_sinceSound += deltaSeconds;
}

void ImpactSound::hit(const Collision& collision)
{
    if (m_sinceSound < m_cooldown) {
        return;
    }
    const Scene& scene = *owner()->scene();
    const Collider* other = scene.find(collision.otherCollider);
    const auto* node = dynamic_cast<const Node3D*>(owner());
    const Vec3 point = !collision.points.empty() ? collision.points.front() : node ? node->worldPosition() : Vec3{0.0f};
    const ResourceId material = colliderMaterial(physicsSettingsOf(scene.services()), other, point);
    if (play(collision.impulse, point, Ref<PhysicsMaterialData>{material})) {
        m_sinceSound = 0.0f;
    }
}

} // namespace yqlora
