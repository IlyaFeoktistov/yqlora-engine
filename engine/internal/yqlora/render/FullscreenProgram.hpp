#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/rhi/Device.hpp"
#include "yqlora/shader/UniformLayout.hpp"

#include <memory>
#include <span>
#include <string_view>

namespace yqlora {

struct RenderContext;

// Один треугольник на весь экран: вершины строит fullscreen.vert по номеру
// вершины, без буфера.
inline constexpr std::uint32_t kFullscreenTriangleVertices = 3;

// Программа прохода по всему экрану: шейдер движка и конвейер без глубины,
// смешивания и отсечения, в цель формата color.
struct YQLORA_API FullscreenProgram {
    FullscreenProgram(
        const RenderContext& context,
        std::string_view program,
        rhi::Format color,
        std::span<const UniformLayout* const> layouts = {}
    );

    std::unique_ptr<rhi::Shader> shader;
    std::unique_ptr<rhi::Pipeline> pipeline;
};

} // namespace yqlora
