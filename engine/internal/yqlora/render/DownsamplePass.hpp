#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <vector>

namespace yqlora {

struct RenderContext;

// Цепочка уменьшения HDR-текстуры (kHdrColorFormat) для свечения и замера
// яркости: каждая следующая текстура вдвое меньше предыдущей, фильтр из 13
// отсчётов (post/downsample.frag). Отдельные текстуры, а не мипы одной:
// проход читает предыдущий уровень и пишет следующий, а читать текстуру,
// в которую рисуешь, граф не даёт.
class YQLORA_API DownsamplePass {
public:
    // Без предела: до 1 x 1.
    static constexpr int kAllLevels = 0;

    explicit DownsamplePass(const RenderContext& context);
    ~DownsamplePass();

    // Уровни цепочки source от половины его размера: levels штук или до
    // 1 x 1, что раньше (kAllLevels - до 1 x 1).
    std::vector<RenderGraph::TextureId> addTo(
        RenderGraph& graph,
        RenderGraph::TextureId source,
        int levels = kAllLevels
    ) const;

private:
    std::unique_ptr<rhi::Shader> m_shader;
    std::unique_ptr<rhi::Pipeline> m_pipeline;
    std::unique_ptr<rhi::Sampler> m_sampler;
};

} // namespace yqlora
