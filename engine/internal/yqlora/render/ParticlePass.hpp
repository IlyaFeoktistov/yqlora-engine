#pragma once

#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/ViewPass.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace yqlora {

// Эмиттеры частиц вида их материалами, в HDR-цель кадра: один инстансный
// вызов на эмиттер. Частицы прозрачного (по альфе) эмиттера рисуются сзади
// вперёд от камеры вида; у сложения и непрозрачного порядок не важен.
class YQLORA_API ParticlePass {
public:
    explicit ParticlePass(const RenderContext& context);

    // Эмиттеры в открытый проход, в порядке visible (prepareParticles);
    // ресурсы движка - кадра и вида, cameraPosition - камера вида.
    void draw(
        rhi::CommandList& commands,
        const FrameData& frame,
        std::span<const ParticleDrawItem* const> visible,
        const EngineResources& resources,
        const Vec3& cameraPosition
    );

private:
    // Частицы эмиттера для буфера экземпляров: сзади вперёд, если sorted.
    std::span<const ParticleInstance> instancesOf(
        const FrameData& frame,
        const ParticleDrawItem& item,
        bool sorted,
        const Vec3& cameraPosition
    );

    const RenderContext& m_context;
    // Рабочие массивы сортировки, чтобы не выделять память каждый кадр.
    std::vector<std::uint32_t> m_order;
    std::vector<float> m_distances;
    std::vector<ParticleInstance> m_sorted;
};

} // namespace yqlora
