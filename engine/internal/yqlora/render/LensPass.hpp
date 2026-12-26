#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <optional>

namespace yqlora {

class DownsamplePass;
struct RenderContext;

// Свет в объективе: блики ярких источников (post/flare.frag) и световые
// шахты от солнца (post/shafts.frag). Каждый - своя текстура меньше кадра;
// с кадром их складывает проход вывода.
class YQLORA_API LensPass {
public:
    LensPass(const RenderContext& context, const DownsamplePass& downsample);
    ~LensPass();

    // Блики кадра hdr.
    RenderGraph::TextureId addFlare(RenderGraph& graph, RenderGraph::TextureId hdr, const LensFlare& settings) const;

    // Шахты от солнца кадра frame в виде view; nullopt - солнца нет или оно
    // позади камеры, проходов нет.
    std::optional<RenderGraph::TextureId> addShafts(
        RenderGraph& graph,
        RenderGraph::TextureId hdr,
        RenderGraph::TextureId depth,
        const FrameData& frame,
        const ViewData& view,
        const LightShafts& settings
    ) const;

private:
    const RenderContext& m_context;
    const DownsamplePass& m_downsample;
    FullscreenProgram m_flare;
    FullscreenProgram m_shafts;
    std::unique_ptr<rhi::Sampler> m_linear;
};

// Солнце кадра на экране вида view (как uv) и насколько шахты от него
// видны (0..1, гаснут, когда оно уходит за край кадра); nullopt - солнца
// нет или оно позади камеры.
struct SunOnScreen {
    Vec2 uv{0.5f};
    float visibility = 0.0f;
};
YQLORA_API std::optional<SunOnScreen> sunOnScreen(const FrameData& frame, const ViewData& view);

} // namespace yqlora
