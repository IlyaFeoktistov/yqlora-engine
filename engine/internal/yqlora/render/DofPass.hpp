#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

struct RenderContext;

// Глубина резкости (DepthOfField): кружок нерезкости каждой точки по её
// расстоянию и линзе (post/dof.glsl), размытие сбором в половинном размере
// с формой диафрагмы, сведение с резким кадром.
class YQLORA_API DofPass {
public:
    explicit DofPass(const RenderContext& context);
    ~DofPass();

    // Кадр hdr с глубиной depth через линзу камеры вида view.
    RenderGraph::TextureId addTo(
        RenderGraph& graph,
        RenderGraph::TextureId hdr,
        RenderGraph::TextureId depth,
        const ViewData& view,
        const DepthOfField& settings
    ) const;

private:
    const RenderContext& m_context;
    FullscreenProgram m_coc;
    FullscreenProgram m_blur;
    FullscreenProgram m_composite;
    std::unique_ptr<rhi::Sampler> m_linear;
    std::unique_ptr<rhi::Sampler> m_nearest;
};

// Радиус кружка нерезкости в пикселях кадра высотой height при
// (S2 - S1) / S2 = 1 для линзы settings и вертикального угла обзора, у
// которого тангенс половины - tanHalfFov: f^2 / (N (S1 - f)) в долях
// высоты датчика, пополам.
YQLORA_API float circleOfConfusionScale(const DepthOfField& settings, float tanHalfFov, float height);

} // namespace yqlora
