#include "yqlora/core/FrameLoop.hpp"

#include "yqlora/debug/FrameStats.hpp"

#include <chrono>
#include <cstddef>

namespace yqlora {

namespace {

constexpr double kMillisecondsPerSecond = 1000.0;

} // namespace

FrameLoop::FrameLoop(FrameStages& stages, double maxFrameSeconds)
    : m_stages(stages)
    , m_clock(maxFrameSeconds)
{
}

void FrameLoop::reset(double nowSeconds)
{
    m_clock.reset(nowSeconds);
}

bool FrameLoop::runFrame(double nowSeconds)
{
    const float deltaSeconds = m_clock.tick(nowSeconds);
    const bool measured = m_stats && m_stats->active();
    FrameSample* sample = measured ? &m_stats->current() : nullptr;
    if (sample && m_lastFrameStart) {
        sample->frameMs = static_cast<float>((nowSeconds - *m_lastFrameStart) * kMillisecondsPerSecond);
    }
    m_lastFrameStart = nowSeconds;
    using Clock = std::chrono::steady_clock;
    Clock::time_point started = measured ? Clock::now() : Clock::time_point{};
    // Время стадии stage - от конца прошлой; без статистики часы не читаются.
    const auto lap = [&](FrameStage stage) {
        if (sample) {
            const Clock::time_point now = Clock::now();
            sample->stageMs[static_cast<std::size_t>(stage)] = std::chrono::duration<float, std::milli>(now - started)
                                                                   .count();
            started = now;
        }
    };
    if (!m_stages.input()) {
        return false;
    }
    lap(FrameStage::Input);
    m_stages.simulate(deltaSeconds);
    lap(FrameStage::Simulate);
    m_stages.updateTransforms();
    lap(FrameStage::UpdateTransforms);
    m_stages.extract();
    lap(FrameStage::Extract);
    m_stages.render();
    lap(FrameStage::Render);
    m_stages.interface();
    lap(FrameStage::Interface);
    m_stages.present();
    lap(FrameStage::Present);
    if (m_stats) {
        m_stats->finishFrame();
    }

    return true;
}

} // namespace yqlora
