#include "yqlora/audio/AudioSettings.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"

#include <algorithm>

namespace yqlora {

void AudioSettings::setMaxVoices(int voices)
{
    m_maxVoices = std::clamp(voices, kMinVoices, kMaxVoices);
}

const AudioSettings& audioSettingsOf(const EngineServices& services)
{
    static const AudioSettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<AudioSettings>()) : nullptr;

    return section ? static_cast<const AudioSettings&>(*section) : defaults;
}

} // namespace yqlora
