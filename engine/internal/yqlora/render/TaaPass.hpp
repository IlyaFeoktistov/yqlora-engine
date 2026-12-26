#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

class HistoryTextures;
struct RenderContext;

// Сглаживание по кадрам (post/taa.frag): кадр hdr со сдвигом проекции
// смешивается с историей вида, перенесённой по векторам движения. Выход -
// текстура истории этого кадра, дальше её читает постобработка; в
// следующем кадре она станет прошлой.
class YQLORA_API TaaPass {
public:
    TaaPass(const RenderContext& context, HistoryTextures& history);
    ~TaaPass();

    // Что нужно кадру: его цвет, векторы движения, глубина и экспозиция.
    struct Inputs {
        RenderGraph::TextureId hdr = 0;
        RenderGraph::TextureId velocity = 0;
        RenderGraph::TextureId depth = 0;
        RenderGraph::TextureId exposure = 0;
    };

    // Сглаженный кадр вида view в цель target; motion - его прошлый кадр.
    RenderGraph::TextureId addTo(
        RenderGraph& graph,
        const Inputs& inputs,
        const ViewData& view,
        const ViewMotion& motion,
        const void* target,
        float sharpness
    ) const;

private:
    const RenderContext& m_context;
    HistoryTextures& m_history;
    std::unique_ptr<rhi::Shader> m_shader;
    std::unique_ptr<rhi::Pipeline> m_pipeline;
    std::unique_ptr<rhi::Sampler> m_nearest;
    std::unique_ptr<rhi::Sampler> m_linear;
};

// FXAA (post/fxaa.frag) из source в target: картинка после тональной
// компрессии, kOutputColorFormat.
class YQLORA_API FxaaPass {
public:
    explicit FxaaPass(const RenderContext& context);
    ~FxaaPass();

    void addTo(RenderGraph& graph, RenderGraph::TextureId source, RenderGraph::TextureId target) const;

private:
    std::unique_ptr<rhi::Shader> m_shader;
    std::unique_ptr<rhi::Pipeline> m_pipeline;
    std::unique_ptr<rhi::Sampler> m_sampler;
};

} // namespace yqlora
