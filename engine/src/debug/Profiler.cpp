#include "yqlora/debug/Profiler.hpp"

#include <algorithm>
#include <chrono>
#include <format>

namespace yqlora {

struct Profiler::Thread {
    std::string name;
    std::mutex mutex;
    std::vector<ProfileEvent> events = std::vector<ProfileEvent>(kProfileEventsPerThread);
    std::size_t next = 0;
    std::size_t count = 0;
    // Вложенность сейчас: пишет только свой поток.
    std::uint32_t depth = 0;
};

namespace {

// Поток знает свою дорожку у профайлера программы.
thread_local void* t_thread = nullptr;

} // namespace

Profiler::Profiler()
    : m_frames(kProfileFrames)
    , m_frameStart(now())
{
}

Profiler::~Profiler() = default;

std::int64_t Profiler::now()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void Profiler::setEnabled(bool enabled)
{
    std::scoped_lock lock(m_mutex);
    if (enabled && !m_enabled.load(std::memory_order_relaxed)) {
        // Кадр, начатый до включения, неполный: следующий - с нуля.
        m_frameStart = now();
    }
    m_enabled.store(enabled, std::memory_order_relaxed);
}

void Profiler::endFrame()
{
    if (!enabled()) {
        return;
    }
    const std::int64_t end = now();
    std::scoped_lock lock(m_mutex);
    m_frames[m_nextFrame] = {m_frameStart, end};
    m_nextFrame = (m_nextFrame + 1) % kProfileFrames;
    m_frameCount = std::min(m_frameCount + 1, kProfileFrames);
    m_frameStart = end;
}

std::size_t Profiler::frames() const
{
    std::scoped_lock lock(m_mutex);

    return m_frameCount;
}

ProfileFrame Profiler::frame(std::size_t age) const
{
    std::scoped_lock lock(m_mutex);

    return m_frames[(m_nextFrame + kProfileFrames - 1 - age) % kProfileFrames];
}

ProfileCapture Profiler::capture(std::size_t age) const
{
    ProfileCapture result{.frame = frame(age), .tracks = {}};
    std::scoped_lock lock(m_mutex);
    for (const std::unique_ptr<Thread>& thread : m_threads) {
        ProfileTrack track{.thread = thread->name, .events = {}};
        std::scoped_lock events(thread->mutex);
        for (std::size_t i = 0; i < thread->count; ++i) {
            const ProfileEvent&
                event = thread->events[(thread->next + kProfileEventsPerThread - 1 - i) % kProfileEventsPerThread];
            if (event.start >= result.frame.start && event.start < result.frame.end) {
                track.events.push_back(event);
            }
        }
        if (!track.events.empty()) {
            std::ranges::sort(track.events, {}, &ProfileEvent::start);
            result.tracks.push_back(std::move(track));
        }
    }

    return result;
}

Profiler::Thread& Profiler::thread()
{
    if (t_thread) {
        return *static_cast<Thread*>(t_thread);
    }
    std::scoped_lock lock(m_mutex);
    auto created = std::make_unique<Thread>();
    created->name = std::format("Thread {}", m_threads.size() + 1);
    t_thread = created.get();
    m_threads.push_back(std::move(created));

    return *m_threads.back();
}

void Profiler::nameThread(std::string name)
{
    Thread& own = thread();
    std::scoped_lock lock(m_mutex);
    own.name = std::move(name);
}

const char* Profiler::intern(std::string_view name)
{
    std::scoped_lock lock(m_mutex);
    auto found = m_names.find(name);
    if (found == m_names.end()) {
        found = m_names.emplace(std::string(name), std::make_unique<std::string>(name)).first;
    }

    return found->second->c_str();
}

void Profiler::record(const ProfileEvent& event)
{
    Thread& own = thread();
    std::scoped_lock lock(own.mutex);
    own.events[own.next] = event;
    own.next = (own.next + 1) % kProfileEventsPerThread;
    own.count = std::min(own.count + 1, kProfileEventsPerThread);
}

std::uint32_t Profiler::enterZone()
{
    return thread().depth++;
}

void Profiler::leaveZone()
{
    Thread& own = thread();
    own.depth = own.depth > 0 ? own.depth - 1 : 0;
}

Profiler& profiler()
{
    static Profiler instance;

    return instance;
}

ProfileZone::ProfileZone(const char* name)
{
    Profiler& owner = profiler();
    if (owner.enabled()) {
        m_name = name;
        m_depth = owner.enterZone();
        m_start = Profiler::now();
    }
}

ProfileZone::ProfileZone(std::string_view name)
{
    Profiler& owner = profiler();
    if (owner.enabled()) {
        m_name = owner.intern(name);
        m_depth = owner.enterZone();
        m_start = Profiler::now();
    }
}

ProfileZone::~ProfileZone()
{
    if (m_name) {
        Profiler& owner = profiler();
        owner.record({.name = m_name, .start = m_start, .end = Profiler::now(), .depth = m_depth});
        owner.leaveZone();
    }
}

} // namespace yqlora
