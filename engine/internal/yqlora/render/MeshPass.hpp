#pragma once

#include "yqlora/render/DrawBatches.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/ErrorMaterial.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/rhi/Device.hpp"

#include <cstdint>
#include <set>
#include <string>
#include <utility>

namespace yqlora {

// Подмеши вида их материалами, в HDR-цель кадра.
class MeshPass {
public:
    // Откуда глубина непрозрачного: от предпрохода (DepthPrepass) или
    // проход пишет её сам.
    enum class Depth : std::uint8_t {
        Prepassed,
        Written,
    };

    explicit MeshPass(const RenderContext& context);
    ~MeshPass();

    // Вызовы draws (по видимым подмешам, Prepare) в открытый проход;
    // ресурсы движка - кадра и вида, к которому относится проход. С
    // предпроходом группы - те же, что у него: иначе глубина разойдётся.
    void draw(
        rhi::CommandList& commands,
        const FrameData& frame,
        const DrawBatches& draws,
        const EngineResources& resources,
        Depth depth = Depth::Prepassed
    );

private:
    const RenderContext& m_context;
    ErrorMaterial m_error;
    // Замены, о которых уже сказано в логе: шейдер и имя поля.
    std::set<std::pair<ResourceId, std::string>> m_reportedOverrides;
};

} // namespace yqlora
