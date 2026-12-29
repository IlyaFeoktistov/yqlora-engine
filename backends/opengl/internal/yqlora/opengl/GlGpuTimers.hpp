#pragma once

#include "yqlora/rhi/RhiTypes.hpp"

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora::opengl {

// Зоны времени видеокарты на метках времени GL (glQueryCounter с
// GL_TIMESTAMP): метки ставятся в поток команд в начале и конце зоны, их
// значения читаются, когда готовы, - кадрами позже, без ожидания.
class GlGpuTimers {
public:
    GlGpuTimers() = default;
    ~GlGpuTimers();

    GlGpuTimers(const GlGpuTimers&) = delete;
    GlGpuTimers& operator=(const GlGpuTimers&) = delete;

    void begin(std::string_view name);
    void end();
    // Конец кадра: его зоны ждут своих меток, готовые кадры отдают замеры.
    void finishFrame();
    std::vector<rhi::GpuZoneTime> take();

private:
    struct Zone {
        std::string name;
        unsigned int begin = 0;
        unsigned int end = 0;
        int depth = 0;
    };
    using Frame = std::vector<Zone>;

    unsigned int query();
    void release(const Frame& frame);

    std::vector<unsigned int> m_free;
    Frame m_current;
    std::vector<std::size_t> m_open;
    std::deque<Frame> m_pending;
    std::vector<rhi::GpuZoneTime> m_ready;
};

} // namespace yqlora::opengl
