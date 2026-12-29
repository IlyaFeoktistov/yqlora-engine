#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/scene/Layers.hpp"

#include <string_view>
#include <vector>

namespace yqlora {

class EngineServices;

inline constexpr int kDefaultMaxVoices = 32;
inline constexpr int kMinVoices = 1;
inline constexpr int kMaxVoices = 256;
// Лучей стен на кадр: путь звука - 9 лучей, так обновляются около 28 звуков
// за кадр.
inline constexpr int kDefaultAcousticRays = 256;
inline constexpr int kMaxAcousticRays = 8192;
// Земля (поля высот) в геометрии звука - сеткой с таким шагом, метры:
// холмы глушат и отражают так же, а треугольников в сотни раз меньше.
inline constexpr float kAcousticTerrainCell = 4.0f;

// Раздел Audio настроек проекта: шины и сколько звуков сразу. Применяется
// сразу, в том числе во время Play: мир звука читает его каждый кадр.
class YQLORA_API AudioSettings final : public SettingsSection {
public:
    YQLORA_TYPE(AudioSettings, SettingsSection)

    // Сколько звуков звучит сразу; остальные становятся виртуальными: идут
    // молча и возвращаются, когда освободится место.
    int maxVoices() const
    {
        return m_maxVoices;
    }

    // Прижимается к [kMinVoices, kMaxVoices].
    void setMaxVoices(int voices);

    // Дерево шин списком: у каждой имя и родитель. Master есть всегда:
    // если его нет в списке, он - с громкостью 1 и без эффектов.
    const std::vector<AudioBus>& buses() const
    {
        return m_buses;
    }

    void setBuses(std::vector<AudioBus> buses);

    // Шина по имени; nullptr - нет такой.
    const AudioBus* bus(std::string_view name) const;

    // Звук в пространстве через HRTF: в наушниках слышно и сверху, и снизу,
    // и сзади. Игрок может выбрать колонки (AudioChoice), тогда панорама.
    bool binaural() const
    {
        return m_binaural;
    }

    void setBinaural(bool binaural)
    {
        m_binaural = binaural;
    }

    // Стены глушат звуки (лучи через физический мир) - для всего проекта.
    bool occlusion() const
    {
        return m_occlusion;
    }

    void setOcclusion(bool occlusion)
    {
        m_occlusion = occlusion;
    }

    // Отзвук помещения по геометрии мира (Steam Audio): маленькая деревянная
    // комната звучит сухо, каменный зал - гулко, в каньоне эхо. Геометрия -
    // неподвижные коллайдеры слоёв occlusionLayers.
    bool reflections() const
    {
        return m_reflections;
    }

    void setReflections(bool reflections)
    {
        m_reflections = reflections;
    }

    // Звук обходит препятствия по запечённым пробам (AcousticProbes): из
    // соседней комнаты он приходит через дверь, а не сквозь стену. Без проб
    // или выключено - только прямой звук, заглушённый стенами.
    bool pathing() const
    {
        return m_pathing;
    }

    void setPathing(bool pathing)
    {
        m_pathing = pathing;
    }

    // Слои коллайдеров, которые закрывают и отражают звук.
    LayerMask occlusionLayers() const
    {
        return m_occlusionLayers;
    }

    void setOcclusionLayers(LayerMask layers)
    {
        m_occlusionLayers = layers;
    }

    // Сколько лучей стен на кадр для всех звуков: сверх них звуки ждут
    // следующего кадра, первыми идут важные и близкие. Прижимается к
    // [0, kMaxAcousticRays].
    int acousticRaysPerFrame() const
    {
        return m_acousticRays;
    }

    void setAcousticRaysPerFrame(int rays);

private:
    int m_maxVoices = kDefaultMaxVoices;
    bool m_occlusion = true;
    bool m_reflections = true;
    bool m_pathing = true;
    LayerMask m_occlusionLayers = kAllLayers;
    int m_acousticRays = kDefaultAcousticRays;
    std::vector<AudioBus> m_buses = defaultAudioBuses();
    bool m_binaural = true;
};

// Раздел Audio открытого проекта, а без проекта - значения по умолчанию.
YQLORA_API const AudioSettings& audioSettingsOf(const EngineServices& services);

} // namespace yqlora
