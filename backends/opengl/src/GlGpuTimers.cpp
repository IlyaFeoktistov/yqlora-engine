#include "yqlora/opengl/GlGpuTimers.hpp"

#include <glad/gl.h>

#include <cstdint>
#include <utility>

namespace yqlora::opengl {

namespace {

// Столько кадров зоны ждут меток; кадр старше выбрасывается без замера
// (видеокарта отстала, ждать её нельзя).
constexpr std::size_t kMaxPendingFrames = 4;
constexpr double kNanosecondsPerMillisecond = 1.0e6;

bool available(unsigned int query)
{
    GLint ready = GL_FALSE;
    glGetQueryObjectiv(query, GL_QUERY_RESULT_AVAILABLE, &ready);

    return ready == GL_TRUE;
}

std::uint64_t timestamp(unsigned int query)
{
    GLuint64 value = 0;
    glGetQueryObjectui64v(query, GL_QUERY_RESULT, &value);

    return value;
}

} // namespace

GlGpuTimers::~GlGpuTimers()
{
    release(m_current);
    for (const Frame& frame : m_pending) {
        release(frame);
    }
    if (!m_free.empty()) {
        glDeleteQueries(static_cast<GLsizei>(m_free.size()), m_free.data());
    }
}

unsigned int GlGpuTimers::query()
{
    if (m_free.empty()) {
        GLuint created = 0;
        glGenQueries(1, &created);

        return created;
    }
    const unsigned int reused = m_free.back();
    m_free.pop_back();

    return reused;
}

void GlGpuTimers::release(const Frame& frame)
{
    for (const Zone& zone : frame) {
        m_free.push_back(zone.begin);
        if (zone.end != 0) {
            m_free.push_back(zone.end);
        }
    }
}

void GlGpuTimers::begin(std::string_view name)
{
    Zone zone{.name = std::string(name), .begin = query(), .depth = static_cast<int>(m_open.size())};
    glQueryCounter(zone.begin, GL_TIMESTAMP);
    m_open.push_back(m_current.size());
    m_current.push_back(std::move(zone));
}

void GlGpuTimers::end()
{
    if (m_open.empty()) {
        return;
    }
    Zone& zone = m_current[m_open.back()];
    m_open.pop_back();
    zone.end = query();
    glQueryCounter(zone.end, GL_TIMESTAMP);
}

void GlGpuTimers::finishFrame()
{
    // Незакрытые зоны кадра закрываются здесь: метка конца нужна каждой.
    while (!m_open.empty()) {
        end();
    }
    if (!m_current.empty()) {
        m_pending.push_back(std::move(m_current));
        m_current.clear();
    }
    while (!m_pending.empty()) {
        const Frame& frame = m_pending.front();
        // Метки ставятся по порядку: готова последняя - готовы все.
        if (!available(frame.back().end)) {
            break;
        }
        m_ready.clear();
        for (const Zone& zone : frame) {
            const double nanoseconds = static_cast<double>(timestamp(zone.end) - timestamp(zone.begin));
            m_ready.push_back({
                .name = zone.name,
                .milliseconds = static_cast<float>(nanoseconds / kNanosecondsPerMillisecond),
                .depth = zone.depth,
            });
        }
        release(frame);
        m_pending.pop_front();
    }
    while (m_pending.size() > kMaxPendingFrames) {
        release(m_pending.front());
        m_pending.pop_front();
    }
}

std::vector<rhi::GpuZoneTime> GlGpuTimers::take()
{
    return std::exchange(m_ready, {});
}

} // namespace yqlora::opengl
