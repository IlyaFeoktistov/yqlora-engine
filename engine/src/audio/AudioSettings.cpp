#include "yqlora/audio/AudioSettings.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"

#include <algorithm>
#include <utility>

namespace yqlora {

void AudioSettings::setMaxVoices(int voices)
{
    m_maxVoices = std::clamp(voices, kMinVoices, kMaxVoices);
}

void AudioSettings::setAcousticRaysPerFrame(int rays)
{
    m_acousticRays = std::clamp(rays, 0, kMaxAcousticRays);
}

void AudioSettings::setBuses(std::vector<AudioBus> buses)
{
    m_buses = std::move(buses);
}

const AudioBus* AudioSettings::bus(std::string_view name) const
{
    const auto found = std::ranges::find(m_buses, name, &AudioBus::name);

    return found != m_buses.end() ? &*found : nullptr;
}

const AudioSettings& audioSettingsOf(const EngineServices& services)
{
    static const AudioSettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<AudioSettings>()) : nullptr;

    return section ? static_cast<const AudioSettings&>(*section) : defaults;
}

} // namespace yqlora
