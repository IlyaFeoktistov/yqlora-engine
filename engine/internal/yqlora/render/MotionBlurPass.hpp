#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

struct RenderContext;

// Размытие в движении (MotionBlur) по векторам движения и глубине: самый
// длинный смаз по плиткам и их соседям, затем сбор вдоль него с мягким
// сравнением глубин (post/motion_blur.frag).
class YQLORA_API MotionBlurPass {
public:
    // Сторона плитки в пикселях: смаз длиннее неё заходит на соседнюю.
    static constexpr int kTileSize = 16;

    explicit MotionBlurPass(const RenderContext& context);
    ~MotionBlurPass();

    struct Inputs {
        RenderGraph::TextureId color = 0;
        RenderGraph::TextureId velocity = 0;
        RenderGraph::TextureId depth = 0;
    };

    // Смазанный кадр вида view; motion - его прошлый кадр.
    RenderGraph::TextureId addTo(
        RenderGraph& graph,
        const Inputs& inputs,
        const ViewData& view,
        const ViewMotion& motion,
        const MotionBlur& settings
    ) const;

private:
    const RenderContext& m_context;
    FullscreenProgram m_tiles;
    FullscreenProgram m_neighbors;
    FullscreenProgram m_blur;
    std::unique_ptr<rhi::Sampler> m_nearest;
};

} // namespace yqlora
