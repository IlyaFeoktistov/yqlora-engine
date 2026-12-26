#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/PostProcess.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

class DownsamplePass;
struct RenderContext;

// Свечение ярких мест (Bloom): кадр уменьшается цепочкой с фильтром из 13
// отсчётов (первый уровень - с порогом, если он задан), потом уровни снизу
// вверх растягиваются шатром и смешиваются по scatter. Результат - текстура
// вдвое меньше кадра; с кадром его смешивает проход вывода (OutputPass).
// Без порога каждый шаг сохраняет энергию, поэтому видно светится только
// то, что намного ярче белого.
class YQLORA_API BloomPass {
public:
    // Уровней цепочки не больше: от половины 4K последний - около 8 x 4.
    static constexpr int kMaxLevels = 8;

    BloomPass(const RenderContext& context, const DownsamplePass& downsample);
    ~BloomPass();

    // Свечение кадра hdr с настройками settings.
    RenderGraph::TextureId addTo(RenderGraph& graph, RenderGraph::TextureId hdr, const Bloom& settings) const;

private:
    struct Program {
        std::unique_ptr<rhi::Shader> shader;
        std::unique_ptr<rhi::Pipeline> pipeline;
    };

    const RenderContext& m_context;
    const DownsamplePass& m_downsample;
    Program m_prefilter;
    Program m_upsample;
    std::unique_ptr<rhi::Sampler> m_sampler;
};

} // namespace yqlora
