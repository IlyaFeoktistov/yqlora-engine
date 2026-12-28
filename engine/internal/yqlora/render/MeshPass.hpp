#pragma once

#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/ErrorMaterial.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/rhi/Device.hpp"

#include <cstdint>
#include <set>
#include <span>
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

    // Подмеши в открытый проход, в порядке visible (Prepare); ресурсы
    // движка - кадра и вида, к которому относится проход.
    void draw(
        rhi::CommandList& commands,
        const FrameData& frame,
        std::span<const DrawItem* const> visible,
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
