#include "yqlora/audio/AudioChoice.hpp"

#include <algorithm>

namespace yqlora {

std::optional<float> AudioChoice::chosenVolume(std::string_view bus) const
{
    const auto found = m_volumes.find(bus);

    return found != m_volumes.end() ? std::optional(found->second) : std::nullopt;
}

void AudioChoice::setVolume(std::string_view bus, float volume)
{
    const float clamped = std::clamp(volume, 0.0f, 1.0f);
    const auto found = m_volumes.find(bus);
    if (found != m_volumes.end() && found->second == clamped) {
        return;
    }
    m_volumes.insert_or_assign(std::string(bus), clamped);
    ++m_revision;
}

void AudioChoice::reset()
{
    if (!m_volumes.empty()) {
        m_volumes.clear();
        ++m_revision;
    }
}

} // namespace yqlora
