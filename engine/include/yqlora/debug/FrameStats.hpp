#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace yqlora {

// Стадии кадра (FrameLoop) по порядку.
enum class FrameStage : std::uint8_t {
    Input,
    Simulate,
    UpdateTransforms,
    Extract,
    Render,
    Interface,
    Present,
};

inline constexpr std::size_t kFrameStages = 7;

// Сколько показывает оверлей статистики: ничего, строку с главным, всё.
enum class StatsLevel : std::uint8_t {
    Off,
    Short,
    Full,
};

// Время видеокарты одного прохода в миллисекундах; depth - вложенность.
struct GpuPassTime {
    std::string name;
    float milliseconds = 0.0f;
    int depth = 0;
};

// Что стоил один кадр. Счётчики рисования - со всех видов и окон кадра.
struct FrameSample {
    // Время всего кадра на CPU, от начала одного до начала следующего.
    float frameMs = 0.0f;
    std::array<float, kFrameStages> stageMs{};
    std::uint64_t drawCalls = 0;
    std::uint64_t triangles = 0;
    std::uint32_t objectsDrawn = 0;
    std::uint32_t objectsCulled = 0;
    std::uint32_t nodes = 0;
    std::uint32_t components = 0;
    std::uint32_t bodies = 0;
    std::uint32_t awakeBodies = 0;
    // Проходы видеокарты кадра, чьи замеры пришли к концу этого кадра (сам
    // замер - кадрами раньше); пусто - не пришли.
    std::vector<GpuPassTime> gpuPasses{};
    // Время верхних проходов вместе.
    float gpuMs = 0.0f;
};

// Кадров в истории статистики. Вне класса: MinGW берёт статическую
// константу экспортируемого класса из DLL, и тест не линкуется.
inline constexpr std::size_t kFrameStatsHistory = 300;

// Статистика кадров: каждая часть заполняет свои поля текущего кадра,
// finishFrame кладёт его в историю. Пока статистику никто не смотрит
// (active), дорогое не собирается: время стадий, замеры видеокарты,
// обход сцены и история.
class YQLORA_API FrameStats {
public:
    StatsLevel level() const
    {
        return m_level;
    }

    void setLevel(StatsLevel level)
    {
        m_level = level;
    }

    // Выключено -> кратко -> полно -> выключено (действие Statistics).
    void cycleLevel();

    // Можно ли переключать уровень действием: в собранной игре - только с
    // настройкой проекта (DebugSettings).
    bool toggleAllowed() const
    {
        return m_toggleAllowed;
    }

    void setToggleAllowed(bool allowed)
    {
        m_toggleAllowed = allowed;
    }

    // Собирать ли дорогое: оверлей открыт или идёт запись профайлера.
    bool active() const
    {
        return m_level != StatsLevel::Off || m_profiling;
    }

    // Окно профайлера пишет кадры: ему нужны и замеры видеокарты.
    void setProfiling(bool profiling)
    {
        m_profiling = profiling;
    }

    FrameSample& current()
    {
        return m_current;
    }

    // Кадр кончился: в историю (если active), новый - с нуля. Замеры
    // видеокарты, что не пришли, берутся из прошлого кадра.
    void finishFrame();

    // Кадров в истории; at(0) - последний законченный.
    std::size_t size() const
    {
        return m_count;
    }

    const FrameSample& at(std::size_t age) const;

    // Средняя длина кадра за последние frames кадров истории, мс; 0 - истории нет.
    float averageFrameMs(std::size_t frames) const;

private:
    std::vector<FrameSample> m_history = std::vector<FrameSample>(kFrameStatsHistory);
    std::size_t m_next = 0;
    std::size_t m_count = 0;
    FrameSample m_current;
    StatsLevel m_level = StatsLevel::Off;
    bool m_toggleAllowed = true;
    bool m_profiling = false;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(
    yqlora::FrameStage,
    "Input",
    "Simulate",
    "UpdateTransforms",
    "Extract",
    "Render",
    "Interface",
    "Present"
)
YQLORA_ENUM_NAMES(yqlora::StatsLevel, "Off", "Short", "Full")
