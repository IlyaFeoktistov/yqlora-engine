#include "yqlora/debug/FrameStats.hpp"

#include <algorithm>

namespace yqlora {

static_assert(std::size(EnumNames<FrameStage>::names) == kFrameStages);

void FrameStats::cycleLevel()
{
    switch (m_level) {
    case StatsLevel::Off: m_level = StatsLevel::Short; break;
    case StatsLevel::Short: m_level = StatsLevel::Full; break;
    case StatsLevel::Full: m_level = StatsLevel::Off; break;
    }
}

void FrameStats::finishFrame()
{
    if (active()) {
        if (m_current.gpuPasses.empty() && m_count > 0) {
            m_current.gpuPasses = at(0).gpuPasses;
            m_current.gpuMs = at(0).gpuMs;
        }
        m_history[m_next] = std::move(m_current);
        m_next = (m_next + 1) % kFrameStatsHistory;
        m_count = std::min(m_count + 1, kFrameStatsHistory);
    } else {
        m_count = 0;
    }
    m_current = {};
}

const FrameSample& FrameStats::at(std::size_t age) const
{
    return m_history[(m_next + kFrameStatsHistory - 1 - age) % kFrameStatsHistory];
}

float FrameStats::averageFrameMs(std::size_t frames) const
{
    const std::size_t count = std::min(frames, m_count);
    if (count == 0) {
        return 0.0f;
    }
    float sum = 0.0f;
    for (std::size_t i = 0; i < count; ++i) {
        sum += at(i).frameMs;
    }

    return sum / static_cast<float>(count);
}

} // namespace yqlora
