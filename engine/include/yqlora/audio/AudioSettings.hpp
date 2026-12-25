#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"

#include <string_view>
#include <vector>

namespace yqlora {

class EngineServices;

inline constexpr int kDefaultMaxVoices = 32;
inline constexpr int kMinVoices = 1;
inline constexpr int kMaxVoices = 256;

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

private:
    int m_maxVoices = kDefaultMaxVoices;
    std::vector<AudioBus> m_buses = defaultAudioBuses();
    bool m_binaural = true;
};

// Раздел Audio открытого проекта, а без проекта - значения по умолчанию.
YQLORA_API const AudioSettings& audioSettingsOf(const EngineServices& services);

} // namespace yqlora
