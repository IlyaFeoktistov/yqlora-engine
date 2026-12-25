#include "yqlora/audio/AudioDelayLine.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

AudioDelayLine::AudioDelayLine(std::size_t maxFrames)
    // Ещё два отсчёта: задержка maxFrames читает между двумя соседними.
    : m_buffer(maxFrames + 2, 0.0f)
{
}

float AudioDelayLine::read(float delayFrames) const
{
    if (m_buffer.empty()) {
        return 0.0f;
    }
    const std::size_t size = m_buffer.size();
    // Задержка 1 - последний записанный отсчёт; меньше - он же.
    const float delay = std::clamp(delayFrames, 1.0f, static_cast<float>(size - 2));
    const float whole = std::floor(delay);
    const float fraction = delay - whole;
    const auto back = static_cast<std::size_t>(whole);
    const float newer = m_buffer[(m_head + size - back) % size];
    const float older = m_buffer[(m_head + size - back - 1) % size];

    return newer + (older - newer) * fraction;
}

void AudioDelayLine::write(float sample)
{
    if (m_buffer.empty()) {
        return;
    }
    m_buffer[m_head] = sample;
    m_head = (m_head + 1) % m_buffer.size();
}

void AudioDelayLine::clear()
{
    std::ranges::fill(m_buffer, 0.0f);
}

} // namespace yqlora
