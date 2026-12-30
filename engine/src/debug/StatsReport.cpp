#include "yqlora/debug/StatsReport.hpp"

#include "yqlora/debug/ProfileTable.hpp"

#include <algorithm>
#include <format>
#include <iterator>

namespace yqlora {

namespace {

constexpr double kMillisecondsPerSecond = 1000.0;
constexpr double kMedian = 0.5;
constexpr double kPercentile95 = 0.95;
constexpr double kPercentile99 = 0.99;
// Строк зон и проходов в отчёте: дальше мелочь.
constexpr std::size_t kTopZones = 40;
constexpr std::size_t kTopPasses = 40;
// Пробелов отступа на уровень вложенности зоны видеокарты.
constexpr std::size_t kNestIndent = 2;

float percentile(std::vector<float> sorted, double share)
{
    if (sorted.empty()) {
        return 0.0f;
    }
    std::ranges::sort(sorted);
    const auto index = static_cast<std::size_t>(share * static_cast<double>(sorted.size() - 1));

    return sorted[index];
}

} // namespace

void StatsReport::addFrame(const FrameSample& sample, const ProfileCapture& capture)
{
    m_frameMs.push_back(sample.frameMs);
    for (std::size_t i = 0; i < kFrameStages; ++i) {
        m_stageMs[i] += sample.stageMs[i];
    }
    if (!sample.gpuPasses.empty()) {
        m_gpuMs += sample.gpuMs;
        ++m_gpuFrames;
        // Вложенные зоны - под своим именем с отступом по вложенности.
        for (const GpuPassTime& pass : sample.gpuPasses) {
            Sum& sum = m_gpuPasses[std::string(static_cast<std::size_t>(pass.depth) * kNestIndent, ' ') + pass.name];
            sum.total += pass.milliseconds;
            ++sum.calls;
        }
    }
    for (const ProfileZoneRow& row : profileZoneTable(capture)) {
        Sum& sum = m_zones[row.name];
        sum.total += row.totalMs;
        sum.self += row.selfMs;
        sum.calls += row.calls;
        ++sum.frames;
    }
    m_drawCalls += static_cast<double>(sample.drawCalls);
    m_triangles += static_cast<double>(sample.triangles);
    m_objectsDrawn += sample.objectsDrawn;
    m_objectsCulled += sample.objectsCulled;
    m_last = sample;
}

std::string StatsReport::text() const
{
    const auto frames = static_cast<double>(std::max<std::size_t>(m_frameMs.size(), 1));
    double sum = 0.0;
    for (const float milliseconds : m_frameMs) {
        sum += milliseconds;
    }
    const double average = sum / frames;
    std::string out = std::format(
        "frames {}\nframe ms: average {:.2f} ({:.1f} FPS), median {:.2f}, 95% {:.2f}, 99% {:.2f}, worst {:.2f}\n",
        m_frameMs.size(),
        average,
        average > 0.0 ? kMillisecondsPerSecond / average : 0.0,
        percentile(m_frameMs, kMedian),
        percentile(m_frameMs, kPercentile95),
        percentile(m_frameMs, kPercentile99),
        m_frameMs.empty() ? 0.0f : *std::ranges::max_element(m_frameMs)
    );
    out += "\nCPU stages, ms per frame:\n";
    for (std::size_t i = 0; i < kFrameStages; ++i) {
        out += std::format("  {:<18} {:8.3f}\n", EnumNames<FrameStage>::names[i], m_stageMs[i] / frames);
    }
    out += std::format(
        "\ndraw calls {:.0f}, triangles {:.0f}, objects drawn {:.0f}, culled {:.0f} (per frame)\n"
        "nodes {}, components {}, bodies {} ({} awake)\n",
        m_drawCalls / frames,
        m_triangles / frames,
        m_objectsDrawn / frames,
        m_objectsCulled / frames,
        m_last.nodes,
        m_last.components,
        m_last.bodies,
        m_last.awakeBodies
    );
    const double gpuFrames = static_cast<double>(std::max<std::size_t>(m_gpuFrames, 1));
    out += std::format("\nGPU ms per frame: {:.3f} ({} frames timed)\n", m_gpuMs / gpuFrames, m_gpuFrames);
    std::vector<std::pair<std::string, double>> passes;
    for (const auto& [name, pass] : m_gpuPasses) {
        passes.emplace_back(name, pass.total / gpuFrames);
    }
    std::ranges::sort(passes, std::ranges::greater{}, &std::pair<std::string, double>::second);
    for (std::size_t i = 0; i < std::min(passes.size(), kTopPasses); ++i) {
        out += std::format("  {:8.3f}  {}\n", passes[i].second, passes[i].first);
    }
    struct Zone {
        std::string name;
        Sum sum;
    };
    std::vector<Zone> zones;
    for (const auto& [name, zone] : m_zones) {
        zones.push_back({name, zone});
    }
    std::ranges::sort(zones, [](const Zone& a, const Zone& b) {
        return a.sum.self > b.sum.self;
    });
    out += "\nCPU zones by self time, ms per frame (self, total, calls per frame):\n";
    for (std::size_t i = 0; i < std::min(zones.size(), kTopZones); ++i) {
        out += std::format(
            "  {:8.3f} {:8.3f} {:8.1f}  {}\n",
            zones[i].sum.self / frames,
            zones[i].sum.total / frames,
            static_cast<double>(zones[i].sum.calls) / frames,
            zones[i].name
        );
    }

    return out;
}

} // namespace yqlora
