#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/debug/FrameStats.hpp"
#include "yqlora/debug/Profiler.hpp"

#include <array>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace yqlora {

// Замер игры за много кадров (проигрыватель с --stats): копит кадры
// статистики и профайлера и пишет средние текстом - отчёт, который читают
// человек и тот, кто ищет, где тормозит.
class YQLORA_API StatsReport {
public:
    void addFrame(const FrameSample& sample, const ProfileCapture& capture);

    std::size_t frames() const
    {
        return m_frameMs.size();
    }

    // Длительность кадра: среднее, медиана, 95-й и 99-й процентили и
    // худший; стадии CPU; проходы видеокарты; счётчики; самые дорогие зоны
    // по своему времени на кадр.
    std::string text() const;

private:
    struct Sum {
        double total = 0.0;
        double self = 0.0;
        std::size_t calls = 0;
        std::size_t frames = 0;
    };

    std::vector<float> m_frameMs;
    std::array<double, kFrameStages> m_stageMs{};
    double m_gpuMs = 0.0;
    std::size_t m_gpuFrames = 0;
    std::map<std::string, Sum, std::less<>> m_gpuPasses;
    std::map<std::string, Sum, std::less<>> m_zones;
    double m_drawCalls = 0.0;
    double m_triangles = 0.0;
    double m_objectsDrawn = 0.0;
    double m_objectsCulled = 0.0;
    FrameSample m_last;
};

} // namespace yqlora
