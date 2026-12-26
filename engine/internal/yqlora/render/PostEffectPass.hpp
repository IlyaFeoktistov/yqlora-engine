#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <optional>

namespace yqlora {

struct RenderContext;

// Свои эффекты игры (FrameData::postEffects) в точке point: каждый - проход
// по всему кадру материалом своего шейдера с post.glsl, по порядку, вход -
// выход предыдущего. Эффект с долей 0 не попадает в кадр ещё в Extract.
class YQLORA_API PostEffectPass {
public:
    explicit PostEffectPass(const RenderContext& context);
    ~PostEffectPass();

    struct Inputs {
        RenderGraph::TextureId color = 0;
        RenderGraph::TextureId depth = 0;
        // Нет векторов движения - вместо них нули.
        std::optional<RenderGraph::TextureId> velocity{};
    };

    // Кадр после эффектов точки point; без них - inputs.color. resources -
    // ресурсы движка главного вида (блоки Frame и View для шейдера).
    // target - куда пишет последний эффект (иначе - во временную цель).
    RenderGraph::TextureId addTo(
        RenderGraph& graph,
        const FrameData& frame,
        PostEffectPoint point,
        const Inputs& inputs,
        const EngineResources& resources,
        std::optional<RenderGraph::TextureId> target = std::nullopt
    ) const;

private:
    const RenderContext& m_context;
    std::unique_ptr<rhi::Sampler> m_linear;
    std::unique_ptr<rhi::Sampler> m_nearest;
};

} // namespace yqlora
