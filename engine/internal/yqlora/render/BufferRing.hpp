#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/rhi/Device.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace yqlora {

// Место данных в буфере кадра.
struct BufferSlice {
    const rhi::Buffer* buffer = nullptr;
    std::size_t offset = 0;
    std::size_t size = 0;
};

// Данные кадра одного назначения (uniform-блоки, вершины отладочных линий)
// подряд в одном буфере, со смещениями, кратными alignment. Запись не ждёт
// видеокарту, поэтому у каждого из кадров в полёте (rhi::kFramesInFlight)
// свой буфер. Не влезло - заводится буфер побольше; старые живут, пока
// кадр не придёт на их место снова, ведь команды кадра на них ещё ссылаются.
class YQLORA_API BufferRing {
public:
    BufferRing(rhi::Device& device, rhi::BufferUsage usage, std::size_t alignment, std::size_t capacity);

    BufferSlice push(std::span<const std::byte> data);

    // Кадр показан (Device::present): дальше пишется буфер следующего кадра.
    void reset();

    std::size_t capacity() const
    {
        return m_capacity;
    }

private:
    struct Frame {
        std::unique_ptr<rhi::Buffer> buffer;
        std::vector<std::unique_ptr<rhi::Buffer>> retired;
    };

    void grow(std::size_t needed);
    std::unique_ptr<rhi::Buffer> createBuffer() const;

    rhi::Device& m_device;
    rhi::BufferUsage m_usage;
    std::size_t m_alignment;
    std::array<Frame, rhi::kFramesInFlight> m_frames;
    std::size_t m_frame = 0;
    std::size_t m_capacity = 0;
    std::size_t m_cursor = 0;
};

} // namespace yqlora
