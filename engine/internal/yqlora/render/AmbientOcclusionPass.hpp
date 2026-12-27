#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

struct RenderContext;

// Затенение окружением вида: GTAO по глубине предпрохода (post/gtao.frag),
// затем шумоподавление с подъёмом до размера кадра (post/gtao_denoise.frag).
// Выход - текстура kAmbientOcclusionFormat размера глубины, её читает
// shade() через kAmbientOcclusionSlot. Вид без затенения получает
// текстуру 1 x 1 "затенения нет".
class YQLORA_API AmbientOcclusionPass {
public:
    static constexpr rhi::Format kAmbientOcclusionFormat = rhi::Format::Rgba16Float;

    explicit AmbientOcclusionPass(const RenderContext& context);
    ~AmbientOcclusionPass();

    // Затенение вида view по глубине depth, нарисованной его камерой с
    // дрожанием motion.jitter; temporalNoise - шум меняется по кругу
    // дрожания (кадр сглаживает TAA).
    RenderGraph::TextureId addTo(
        RenderGraph& graph,
        RenderGraph::TextureId depth,
        const ViewData& view,
        const ViewMotion& motion,
        bool temporalNoise
    ) const;

    // Текстура вида без затенения.
    RenderGraph::TextureId addNone(RenderGraph& graph) const;

    // Включено ли затенение у эффектов вида: при силе 0 проходов нет.
    static bool active(const AmbientOcclusion& settings);

    const rhi::Sampler& sampler() const
    {
        return *m_nearest;
    }

private:
    const RenderContext& m_context;
    FullscreenProgram m_gtao;
    FullscreenProgram m_denoise;
    std::unique_ptr<rhi::Sampler> m_nearest;
};

} // namespace yqlora
