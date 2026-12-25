#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/audio/SpatialSound.hpp"
#include "yqlora/audio/SurfaceSound.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <limits>
#include <string>
#include <vector>

namespace yqlora {

struct Collision;

// Импульс удара, Н*с: ниже kDefaultMinImpulse тишина (лежание, скольжение),
// от kDefaultFullImpulse и выше - полная громкость. Ящик 10 кг, упавший с
// метра на пол, бьёт примерно на 45 Н*с.
inline constexpr float kDefaultMinImpulse = 1.0f;
inline constexpr float kDefaultFullImpulse = 40.0f;
inline constexpr float kDefaultPitchVariation = 0.08f;
inline constexpr float kDefaultImpactCooldown = 0.1f;
// Самый тихий удар (на minImpulse), дБ: дальше громкость растёт к 0 дБ на
// fullImpulse ровно на слух, по децибелам.
inline constexpr float kQuietestImpactDecibels = -30.0f;

// Звук удара тела: разовый звук, когда тело узла начинает касаться чего-то,
// в первой точке касания, с громкостью по силе удара. Клипы - по материалу
// другого коллайдера (surfaces), иначе clips.
class YQLORA_API ImpactSound final : public Component {
public:
    YQLORA_TYPE(ImpactSound, Component)

    const std::vector<Ref<AudioClipAsset>>& clips() const
    {
        return m_clips;
    }

    void setClips(std::vector<Ref<AudioClipAsset>> clips)
    {
        m_clips = std::move(clips);
    }

    const std::vector<SurfaceSound>& surfaces() const
    {
        return m_surfaces;
    }

    void setSurfaces(std::vector<SurfaceSound> surfaces)
    {
        m_surfaces = std::move(surfaces);
    }

    const std::string& bus() const
    {
        return m_bus;
    }

    void setBus(std::string bus)
    {
        m_bus = std::move(bus);
    }

    // Громкость самого сильного удара, 0..1.
    float volume() const
    {
        return m_volume;
    }

    void setVolume(float volume);

    float minImpulse() const
    {
        return m_minImpulse;
    }

    void setMinImpulse(float impulse);

    // Не меньше minImpulse.
    float fullImpulse() const
    {
        return m_fullImpulse;
    }

    void setFullImpulse(float impulse);

    // Высота каждого звука случайно в пределах 1 +- pitchVariation, 0..1.
    float pitchVariation() const
    {
        return m_pitchVariation;
    }

    void setPitchVariation(float variation);

    // Секунд между двумя звуками тела: отскок звучит одним ударом.
    float cooldown() const
    {
        return m_cooldown;
    }

    void setCooldown(float seconds);

    const SpatialSound& spatialSound() const
    {
        return m_spatial;
    }

    void setSpatialSound(const SpatialSound& spatial);

    // Удар силы impulse в точке point о поверхность из материала material
    // (пустой - материал по умолчанию раздела Physics) сейчас, без касания и
    // без cooldown: дверь, падение по своей логике. false - тише minImpulse,
    // нет клипа или сцена не звучит.
    bool play(float impulse, const Vec3& point, Ref<PhysicsMaterialData> material = {});

    // Что и как громко прозвучало последним; пустой Ref - ещё ничего.
    Ref<AudioClipAsset> lastClip() const
    {
        return m_lastClip;
    }

    float lastVolume() const
    {
        return m_lastVolume;
    }

protected:
    void onEnable() override;
    void onDisable() override;
    void onUpdate(float deltaSeconds) override;

private:
    void hit(const Collision& collision);

    std::vector<Ref<AudioClipAsset>> m_clips;
    std::vector<SurfaceSound> m_surfaces;
    std::string m_bus = std::string(kEffectsBus);
    float m_volume = 1.0f;
    float m_minImpulse = kDefaultMinImpulse;
    float m_fullImpulse = kDefaultFullImpulse;
    float m_pitchVariation = kDefaultPitchVariation;
    float m_cooldown = kDefaultImpactCooldown;
    SpatialSound m_spatial;
    ClipChooser m_chooser;
    Connection m_connection;
    // Секунд с прошлого звука от касания; с начала - сколько угодно.
    float m_sinceSound = std::numeric_limits<float>::infinity();
    Ref<AudioClipAsset> m_lastClip;
    float m_lastVolume = 0.0f;
};

} // namespace yqlora
