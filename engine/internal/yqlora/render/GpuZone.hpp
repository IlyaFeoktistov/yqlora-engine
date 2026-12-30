#pragma once

#include "yqlora/rhi/CommandList.hpp"

#include <string_view>

namespace yqlora {

// Вложенная зона времени видеокарты на область видимости, если статистику
// смотрят (RenderContext::gpuZones): часть прохода в замере отдельно.
class GpuZone {
public:
    GpuZone(rhi::CommandList& commands, bool enabled, std::string_view name)
        : m_commands(enabled ? &commands : nullptr)
    {
        if (m_commands) {
            m_commands->beginGpuZone(name);
        }
    }

    ~GpuZone()
    {
        if (m_commands) {
            m_commands->endGpuZone();
        }
    }

    GpuZone(const GpuZone&) = delete;
    GpuZone& operator=(const GpuZone&) = delete;

private:
    rhi::CommandList* m_commands;
};

} // namespace yqlora
