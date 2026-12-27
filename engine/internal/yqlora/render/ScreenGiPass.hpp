#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

class HistoryTextures;
struct RenderContext;

// Экранное GI вида поверх сетки проб: лучи в глубине кадра
// (post/ssgi_trace.frag, половина разрешения) берут свет прошлого кадра
// вида, шум убирают post/ssgi_denoise.frag и прошлые кадры. Свет прошлого
// кадра - копия HDR-цели вида после его основного прохода (addColorCopy).
// Рядом - расстояние до поверхности в каждом пикселе
// (post/surface_distance.frag): по нему shade() берёт экранное GI только
// для той поверхности, для которой оно посчитано.
class YQLORA_API ScreenGiPass {
public:
    static constexpr rhi::Format kScreenGiFormat = rhi::Format::Rgba16Float;
    static constexpr rhi::Format kDistanceFormat = rhi::Format::R32Float;
    // Во сколько раз трасса меньше кадра по стороне.
    static constexpr int kScale = 2;

    ScreenGiPass(const RenderContext& context, HistoryTextures& history);
    ~ScreenGiPass();

    struct ViewInputs {
        const ViewData& view;
        const ViewMotion& motion;
        const void* target = nullptr;
        RenderGraph::TextureId depth = 0;
        RenderGraph::TextureId exposure = 0;
        float radius = 0.0f;
        float intensity = 1.0f;
    };

    struct Textures {
        RenderGraph::TextureId screenGi = 0;
        RenderGraph::TextureId surfaceDistance = 0;
        // Куда копировать свет этого кадра вида для следующего; nullopt -
        // экранного GI нет.
        std::optional<RenderGraph::TextureId> colorHistory{};
    };

    Textures addTo(RenderGraph& graph, const ViewInputs& inputs) const;

    // Текстуры вида без экранного GI.
    Textures addNone(RenderGraph& graph) const;

    // Свет вида color (после основного прохода) - в историю для следующего кадра.
    void addColorCopy(RenderGraph& graph, RenderGraph::TextureId color, RenderGraph::TextureId history) const;

    // Есть ли экранное GI у сетки кадра.
    static bool active(const std::optional<GiVolumeData>& gi);

    const rhi::Sampler& sampler() const
    {
        return *m_nearest;
    }

private:
    const RenderContext& m_context;
    HistoryTextures& m_history;
    FullscreenProgram m_trace;
    FullscreenProgram m_denoise;
    FullscreenProgram m_distance;
    FullscreenProgram m_copy;
    std::unique_ptr<rhi::Sampler> m_nearest;
    std::unique_ptr<rhi::Sampler> m_linear;
    std::unique_ptr<rhi::Texture> m_noScreenGi;
    std::unique_ptr<rhi::Texture> m_noDistance;
};

} // namespace yqlora
