#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <span>

namespace yqlora {

class HistoryTextures;
struct RenderContext;

// Объёмный туман вида: сетка ячеек вдоль вида (объёмная текстура, ячейка -
// kCellPixels x kCellPixels пикселей кадра, срезы по глубине как в
// fog_grid.glsl). Срез за проходом: сначала в каждой ячейке плотность и
// рассеянный свет (post/fog_inject.frag, с прошлым кадром из истории
// вида), потом свет и пропускание по лучу до каждого среза
// (post/fog_integrate.frag). Итог читают shade() и небо через
// kVolumetricFogSlot.
class YQLORA_API VolumetricFogPass {
public:
    static constexpr rhi::Format kFogFormat = rhi::Format::Rgba16Float;
    static constexpr int kCellPixels = 8;

    VolumetricFogPass(const RenderContext& context, HistoryTextures& history);
    ~VolumetricFogPass();

    // Что проходам тумана нужно от вида.
    struct ViewInputs {
        const ViewData& view;
        const ViewMotion& motion;
        // Цель кадра: с камерой вида она находит историю тумана.
        const void* target = nullptr;
        // Размер кадра, пиксели.
        IVec2 frameSize{0};
        // Кадр сглаживает TAA: ячейки дрожат и смешиваются с прошлым кадром.
        bool temporal = false;
        // Ресурсы движка вида (свет, тени, свет неба) и их текстуры в графе.
        EngineResources resources;
        EngineTextureIds textures;
    };

    // Туман вида; volumes - объёмы тумана кадра.
    RenderGraph::TextureId addTo(
        RenderGraph& graph,
        const ViewInputs& inputs,
        std::span<const FogVolumeData> volumes
    ) const;

    // Текстура вида без тумана.
    RenderGraph::TextureId addNone(RenderGraph& graph) const;

    // Есть ли туман у эффектов вида в кадре, где объёмов тумана volumes:
    // включённый туман без своей плотности сгущают одни объёмы.
    static bool active(const VolumetricFog& settings, std::size_t volumes);

    // Срезов сетки у эффектов вида; 0 - тумана нет.
    static int slicesOf(const VolumetricFog& settings, std::size_t volumes);

    const rhi::Sampler& sampler() const
    {
        return *m_linear;
    }

private:
    const RenderContext& m_context;
    HistoryTextures& m_history;
    FullscreenProgram m_inject;
    FullscreenProgram m_integrate;
    std::unique_ptr<rhi::Sampler> m_linear;
    std::unique_ptr<rhi::Sampler> m_nearest;
    // 1 x 1 x 1: света нет, пропускание 1.
    std::unique_ptr<rhi::Texture> m_none;
};

} // namespace yqlora
