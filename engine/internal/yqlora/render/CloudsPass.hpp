#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

class HistoryTextures;
struct RenderContext;

// Облака неба вида. Шум облаков (post/cloud_noise.frag) - две объёмные
// текстуры, которые рисуются один раз, срез за проход. Облака рисует
// вариант облаков шейдера неба (clouds.glsl) в цель в половине разрешения
// кадра, затем post/clouds_resolve.frag смешивает их с прошлыми кадрами
// (история вида). Итог небо кладёт поверх себя через kCloudsSlot.
class YQLORA_API CloudsPass {
public:
    static constexpr rhi::Format kCloudsFormat = rhi::Format::Rgba16Float;
    static constexpr int kShapeSize = 128;
    static constexpr int kDetailSize = 64;
    // Во сколько раз цель облаков меньше кадра по стороне.
    static constexpr int kScale = 2;

    CloudsPass(const RenderContext& context, HistoryTextures& history);
    ~CloudsPass();

    struct Noise {
        RenderGraph::TextureId shape = 0;
        RenderGraph::TextureId detail = 0;
    };

    // Текстуры шума в графе; в первый раз - и проходы, которые их рисуют.
    Noise addNoise(RenderGraph& graph);

    // Что проходу облаков нужно от вида.
    struct ViewInputs {
        const FrameData& frame;
        const ViewData& view;
        const ViewMotion& motion;
        // Цель кадра: с камерой вида она находит историю облаков.
        const void* target = nullptr;
        IVec2 frameSize{0};
        // Ресурсы движка вида (с шумом облаков) и их текстуры в графе.
        EngineResources resources;
        EngineTextureIds textures;
    };

    RenderGraph::TextureId addTo(RenderGraph& graph, const ViewInputs& inputs) const;

    // Текстура вида без облаков.
    RenderGraph::TextureId addNone(RenderGraph& graph) const;

    // Рисует ли небо кадра облака: у шейдера неба есть их вариант, а у
    // материала включено поле kCloudsField.
    static bool active(const FrameData& frame);

    const rhi::Sampler& noiseSampler() const
    {
        return *m_repeat;
    }

    const rhi::Sampler& cloudsSampler() const
    {
        return *m_linear;
    }

private:
    const RenderContext& m_context;
    HistoryTextures& m_history;
    FullscreenProgram m_noise;
    FullscreenProgram m_resolve;
    std::unique_ptr<rhi::Sampler> m_repeat;
    std::unique_ptr<rhi::Sampler> m_linear;
    std::unique_ptr<rhi::Texture> m_shape;
    std::unique_ptr<rhi::Texture> m_detail;
    bool m_noiseDrawn = false;
    // 1 x 1: облаков нет, небо проходит целиком.
    std::unique_ptr<rhi::Texture> m_none;
};

} // namespace yqlora
