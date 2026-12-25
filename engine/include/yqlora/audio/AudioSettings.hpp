#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"

namespace yqlora {

class EngineServices;

inline constexpr int kDefaultMaxVoices = 32;
inline constexpr int kMinVoices = 1;
inline constexpr int kMaxVoices = 256;

// Раздел Audio настроек проекта. Применяется сразу, в том числе во время
// Play: мир звука читает его каждый кадр.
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

private:
    int m_maxVoices = kDefaultMaxVoices;
};

// Раздел Audio открытого проекта, а без проекта - значения по умолчанию.
YQLORA_API const AudioSettings& audioSettingsOf(const EngineServices& services);

} // namespace yqlora
