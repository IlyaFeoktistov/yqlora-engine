#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/rhi/Device.hpp"

#include <span>

namespace yqlora {

// Векторы движения вида: непрозрачные подмеши ещё раз, вариантом
// YQLORA_VELOCITY шейдера своего материала, в цель kVelocityFormat поверх
// глубины, которую они уже нарисовали. Пишет только видимая поверхность;
// альфа-тест материала работает и здесь. Где ничего не нарисовано (небо),
// остаётся kNoVelocity: сдвиг там считает TAA по глубине и камере.
class YQLORA_API VelocityPass {
public:
    static constexpr rhi::Format kVelocityFormat = rhi::Format::Rg16Float;
    // Сдвига нет: так стирается цель. Больше любого сдвига на экране и
    // точно представим в половинном float.
    static constexpr float kNoVelocity = 64.0f;

    explicit VelocityPass(const RenderContext& context);
    ~VelocityPass();

    // Подмеши opaque вида в открытый проход; motion - прошлый кадр вида.
    void draw(
        rhi::CommandList& commands,
        const FrameData& frame,
        std::span<const DrawItem* const> opaque,
        const ViewMotion& motion,
        const EngineResources& resources
    ) const;

private:
    const RenderContext& m_context;
};

} // namespace yqlora
