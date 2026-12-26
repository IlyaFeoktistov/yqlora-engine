#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/audio/SpatialSound.hpp"
#include "yqlora/audio/SurfaceSound.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/Node.hpp"

#include <optional>
#include <string>
#include <vector>

namespace yqlora {

// Метров на шаг под ходьбу готового PlayerController (4 м/с): около двух
// шагов в секунду, как у идущего человека; шаг человека в жизни короче, но и
// ходит он медленнее, а частота шагов на слух важнее их длины.
inline constexpr float kDefaultStride = 1.8f;
// Насколько ниже узла (обычно он у ног) ещё земля, м.
inline constexpr float kDefaultGroundDistance = 0.3f;
inline constexpr float kDefaultLandingVolume = 1.0f;
inline constexpr float kDefaultStepVolume = 0.7f;
inline constexpr float kDefaultStepPitchVariation = 0.06f;
// Падение короче этого - не приземление, а ступенька, с.
inline constexpr float kMinFallSeconds = 0.3f;

// Шаги: звук на каждые stride метров, пройденные по земле, а с заданными
// стопами feet (кости модели) - когда стопа опускается на землю после
// подъёма, в такт анимации. Высота стопы - над землёй под ней (на лестнице
// тоже), отсчёт - от самой низкой, на которой она стояла. Земля и её
// материал - по лучу вниз от узла или стопы; с CharacterController на узле
// стоит ли он, говорит контроллер. Приземление после падения - шаг
// громкостью landingVolume.
class YQLORA_API FootstepSounds final : public Component {
public:
    YQLORA_TYPE(FootstepSounds, Component)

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

    float volume() const
    {
        return m_volume;
    }

    void setVolume(float volume);

    float landingVolume() const
    {
        return m_landingVolume;
    }

    void setLandingVolume(float volume);

    // Метров между шагами, больше нуля.
    float stride() const
    {
        return m_stride;
    }

    void setStride(float stride);

    float pitchVariation() const
    {
        return m_pitchVariation;
    }

    void setPitchVariation(float variation);

    // Слои, которые считаются землёй.
    LayerMask groundLayers() const
    {
        return m_groundLayers;
    }

    void setGroundLayers(LayerMask layers)
    {
        m_groundLayers = layers;
    }

    float groundDistance() const
    {
        return m_groundDistance;
    }

    void setGroundDistance(float distance);

    const SpatialSound& spatialSound() const
    {
        return m_spatial;
    }

    void setSpatialSound(const SpatialSound& spatial);

    // Стопы, по которым звучат шаги; пусто - шаги по stride.
    const std::vector<NodeRef>& feet() const
    {
        return m_feet;
    }

    void setFeet(std::vector<NodeRef> feet);

    // Шаг сейчас, по земле под узлом (шаг по событию анимации). false - нет
    // клипа или сцена не звучит.
    bool step();

    // Стоит на земле в этот кадр.
    bool grounded() const
    {
        return m_grounded;
    }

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
    void onUpdate(float deltaSeconds) override;

private:
    // Земля под узлом: точка и материал; nullopt - её нет в groundDistance.
    struct Ground {
        Vec3 point{0.0f};
        ResourceId material = 0;
    };
    std::optional<Ground> findGround() const;
    std::optional<Ground> findGround(const Vec3& from) const;
    bool play(float volume);
    bool play(float volume, const std::optional<Ground>& ground);
    // Шаги по стопам: звук, когда стопа опустилась.
    void stepByFeet(bool grounded);

    // Стопа: самая низкая высота над землёй, на которой она стояла, и поднята
    // ли она сейчас.
    struct Foot {
        std::optional<float> lowest;
        bool lifted = false;
    };

    std::vector<Ref<AudioClipAsset>> m_clips;
    std::vector<SurfaceSound> m_surfaces;
    std::string m_bus = std::string(kEffectsBus);
    float m_volume = kDefaultStepVolume;
    float m_landingVolume = kDefaultLandingVolume;
    float m_stride = kDefaultStride;
    float m_pitchVariation = kDefaultStepPitchVariation;
    LayerMask m_groundLayers = kAllLayers;
    float m_groundDistance = kDefaultGroundDistance;
    SpatialSound m_spatial;
    std::vector<NodeRef> m_feet;
    std::vector<Foot> m_footStates;
    ClipChooser m_chooser;
    std::optional<Vec3> m_lastPosition;
    float m_walked = 0.0f;
    bool m_grounded = false;
    float m_airSeconds = 0.0f;
    Ref<AudioClipAsset> m_lastClip;
    float m_lastVolume = 0.0f;
};

} // namespace yqlora
