#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

struct RenderContext;

// Контур предметов (Outline) по HDR-кадру до сглаживания (post/outline.frag):
// края по скачку глубины, рёбра по нормалям из глубины.
class YQLORA_API OutlineEffectPass {
public:
    explicit OutlineEffectPass(const RenderContext& context);
    ~OutlineEffectPass();

    // Рисуется ли контур: включён и не нулевой силы.
    static bool active(const Outline& settings);

    // Кадр hdr с контуром по глубине depth камеры вида view: новая текстура.
    RenderGraph::TextureId addTo(
        RenderGraph& graph,
        RenderGraph::TextureId hdr,
        RenderGraph::TextureId depth,
        const ViewData& view,
        const Outline& settings
    ) const;

private:
    const RenderContext& m_context;
    FullscreenProgram m_program;
    std::unique_ptr<rhi::Sampler> m_nearest;
};

} // namespace yqlora
