#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <optional>

namespace yqlora {

class DownsamplePass;
class HistoryTextures;
struct RenderContext;

// Экспозиция вида - текстура 1 x 1 (kExposureFormat) с множителем яркости,
// которую шейдеры читают через exposure(). Ручная экспозиция камеры
// записывается в неё очисткой цели. Автоэкспозиция (AutoExposure) держит
// её в истории вида: кадр рисуется с экспозицией прошлого кадра, потом
// яркость нарисованного сжимается до одного текселя, и новая экспозиция
// идёт к ней со своей скоростью. Опоздание на кадр при таких скоростях не
// видно, а результат не возвращается на процессор.
class YQLORA_API ExposurePass {
public:
    static constexpr rhi::Format kExposureFormat = rhi::Format::R32Float;

    ExposurePass(const RenderContext& context, HistoryTextures& history, const DownsamplePass& downsample);
    ~ExposurePass();

    // Экспозиция вида в графе кадра.
    struct ViewExposureIds {
        // С ней рисуется вид: готова до его проходов.
        RenderGraph::TextureId drawn = 0;
        // Автоэкспозиция: куда пишется экспозиция следующего кадра.
        std::optional<RenderGraph::TextureId> next{};
        // Прошлой экспозиции нет: следующая ставится сразу, без привыкания.
        bool fresh = false;
    };

    // Текстура, с которой рисуется вид view кадра в цель target.
    ViewExposureIds addTo(RenderGraph& graph, const ViewData& view, const void* target) const;

    // Автоэкспозиция вида после того, как кадр нарисован в hdr: замер и
    // привыкание за deltaTime секунд. Без автоэкспозиции ничего не делает.
    void addAdaptation(
        RenderGraph& graph,
        const ViewData& view,
        const ViewExposureIds& ids,
        RenderGraph::TextureId hdr,
        float deltaTime
    ) const;

    const rhi::Sampler& sampler() const
    {
        return *m_sampler;
    }

private:
    struct Program {
        std::unique_ptr<rhi::Shader> shader;
        std::unique_ptr<rhi::Pipeline> pipeline;
    };

    const RenderContext& m_context;
    HistoryTextures& m_history;
    const DownsamplePass& m_downsample;
    Program m_luminance;
    Program m_adapt;
    std::unique_ptr<rhi::Sampler> m_sampler;
    std::unique_ptr<rhi::Sampler> m_linearSampler;
};

} // namespace yqlora
