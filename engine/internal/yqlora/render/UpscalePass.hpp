#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

struct RenderContext;

// Растягивание кадра, нарисованного в меньшем размере (масштаб рендера), до
// итоговой цели: AMD FSR 1, сначала EASU в промежуточную цель размера
// итоговой, затем RCAS с резкостью в итоговую. Кадр - уже после тональной
// компрессии, в sRGB-кодировке (kOutputColorFormat), как ждёт FSR.
class YQLORA_API UpscalePass {
public:
    // Ступени ослабления резкости RCAS при резкости 0; при 1 - ни одной.
    static constexpr float kSoftestSharpnessStops = 2.0f;

    explicit UpscalePass(const RenderContext& context);
    ~UpscalePass();

    // sharpness от 0 до 1.
    void addTo(RenderGraph& graph, RenderGraph::TextureId source, RenderGraph::TextureId target, float sharpness) const;

private:
    struct Stage {
        std::unique_ptr<rhi::Shader> shader;
        std::unique_ptr<rhi::Pipeline> pipeline;
    };

    Stage makeStage(std::string_view program) const;

    const RenderContext& m_context;
    Stage m_easu;
    Stage m_rcas;
    std::unique_ptr<rhi::Sampler> m_sampler;
};

} // namespace yqlora
