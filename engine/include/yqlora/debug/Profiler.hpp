#pragma once

#include "yqlora/core/Export.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

// Зона профайлера: время от этой строки до конца области видимости, в
// дорожке своего потока. name - строка, что живёт всю программу (литерал);
// имя из данных (проход графа, система) - ProfileZone(std::string_view).
// Пока профайлер выключен, зона стоит одно чтение флага.
#define YQLORA_PROFILE_ZONE(name) const ::yqlora::ProfileZone YQLORA_PROFILE_JOIN(yqloraProfileZone, __LINE__)(name)
#define YQLORA_PROFILE_JOIN(a, b) YQLORA_PROFILE_JOIN_INNER(a, b)
#define YQLORA_PROFILE_JOIN_INNER(a, b) a##b

namespace yqlora {

// Законченная зона: имя, начало и конец в наносекундах часов профайлера,
// вложенность в своём потоке (0 - верхняя).
struct ProfileEvent {
    const char* name = nullptr;
    std::int64_t start = 0;
    std::int64_t end = 0;
    std::uint32_t depth = 0;
};

// Начало и конец кадра (FrameLoop) в наносекундах часов профайлера.
struct ProfileFrame {
    std::int64_t start = 0;
    std::int64_t end = 0;
};

// Зоны потока, начатые в одном кадре, по началу.
struct ProfileTrack {
    std::string thread;
    std::vector<ProfileEvent> events;
};

struct ProfileCapture {
    ProfileFrame frame;
    std::vector<ProfileTrack> tracks;
};

// Кадров в истории профайлера и зон в кольце одного потока. Вне класса:
// MinGW берёт статические константы экспортируемого класса из DLL.
inline constexpr std::size_t kProfileFrames = 300;
inline constexpr std::size_t kProfileEventsPerThread = std::size_t{1} << 16;

// Зоны всех потоков программы: у каждого потока своё кольцо последних
// зон, у профайлера - кольцо последних кадров. Один на программу, как лог:
// зону ставят в любом месте кода, куда службы не передать.
class YQLORA_API Profiler {
public:
    Profiler();
    ~Profiler();

    Profiler(const Profiler&) = delete;
    Profiler& operator=(const Profiler&) = delete;

    bool enabled() const
    {
        return m_enabled.load(std::memory_order_relaxed);
    }

    // Включённый пишет зоны и кадры; выключение историю не стирает.
    void setEnabled(bool enabled);

    // Конец кадра: следующий начинается сейчас (FrameLoop после present).
    void endFrame();

    // Законченных кадров в истории; frame(0) - последний.
    std::size_t frames() const;
    ProfileFrame frame(std::size_t age) const;

    // Зоны кадра frame(age) по потокам; потоки без зон в нём пропущены.
    ProfileCapture capture(std::size_t age) const;

    // Имя текущего потока в дорожках ("Main", "Worker 2").
    void nameThread(std::string name);

    // Наносекунды часов профайлера (монотонные).
    static std::int64_t now();

    // Строка name, что живёт до конца программы: имена зон из данных.
    const char* intern(std::string_view name);

    // Для ProfileZone: зона текущего потока закончилась.
    void record(const ProfileEvent& event);
    // Вложенность текущего потока: зона начинается и заканчивается.
    std::uint32_t enterZone();
    void leaveZone();

private:
    struct Thread;

    Thread& thread();

    std::atomic<bool> m_enabled{false};
    mutable std::mutex m_mutex;
    std::vector<std::unique_ptr<Thread>> m_threads;
    std::vector<ProfileFrame> m_frames;
    std::size_t m_nextFrame = 0;
    std::size_t m_frameCount = 0;
    std::int64_t m_frameStart = 0;
    // Строки имён живут отдельно от ключей: указатель не меняется.
    std::map<std::string, std::unique_ptr<std::string>, std::less<>> m_names;
};

// Профайлер программы.
YQLORA_API Profiler& profiler();

class YQLORA_API ProfileZone {
public:
    explicit ProfileZone(const char* name);
    explicit ProfileZone(std::string_view name);
    ~ProfileZone();

    ProfileZone(const ProfileZone&) = delete;
    ProfileZone& operator=(const ProfileZone&) = delete;

private:
    const char* m_name = nullptr;
    std::int64_t m_start = 0;
    std::uint32_t m_depth = 0;
};

} // namespace yqlora
