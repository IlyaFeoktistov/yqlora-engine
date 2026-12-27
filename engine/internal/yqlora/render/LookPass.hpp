#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/PostProcess.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

struct RenderContext;

// Вид картинки после тональной компрессии (post/look.frag): крупные
// пиксели, изгиб объектива, цветная кайма, виньетка, полосы цвета, зерно -
// одним проходом, kOutputColorFormat.
class YQLORA_API LookPass {
public:
    explicit LookPass(const RenderContext& context);
    ~LookPass();

    // Нужен ли проход: включён хотя бы один из эффектов.
    static bool needed(const PostProcessEffects& effects);

    // time - секунды кадра: зерно своё в каждом кадре.
    void addTo(
        RenderGraph& graph,
        RenderGraph::TextureId source,
        RenderGraph::TextureId target,
        const PostProcessEffects& effects,
        float time
    ) const;

private:
    const RenderContext& m_context;
    FullscreenProgram m_program;
    std::unique_ptr<rhi::Sampler> m_sampler;
};

} // namespace yqlora
