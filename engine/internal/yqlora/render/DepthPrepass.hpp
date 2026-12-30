#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/DrawBatches.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/ErrorMaterial.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/rhi/Device.hpp"

namespace yqlora {

// Предпроход вида: непрозрачные подмеши пишут глубину раньше основного
// прохода, и тот красит каждый видимый пиксель один раз (сравнение
// LessEqual без записи глубины); по этой глубине до основного прохода
// считается затенение окружением. Если кадру нужны векторы движения, тот же
// проход рисует вариантом YQLORA_VELOCITY шейдера материала и пишет их в
// цель kVelocityFormat, иначе - вариантом глубины, без цвета. Альфа-тест
// материала работает и здесь. Где ничего не нарисовано (небо), остаётся
// kNoVelocity: сдвиг там считает TAA по глубине и камере.
class YQLORA_API DepthPrepass {
public:
    static constexpr rhi::Format kVelocityFormat = rhi::Format::Rg16Float;
    // Сдвига нет: так стирается цель. Больше любого сдвига на экране и
    // точно представим в половинном float.
    static constexpr float kNoVelocity = 64.0f;

    explicit DepthPrepass(const RenderContext& context);
    ~DepthPrepass();

    // Вызовы opaque (непрозрачное вида) в открытый проход; motion - прошлый
    // кадр вида, nullptr - без векторов движения (проход только с глубиной).
    // Группы - те же, что потом у основного прохода, и собраны с
    // batchFilter.
    void draw(
        rhi::CommandList& commands,
        const FrameData& frame,
        const DrawBatches& opaque,
        const ViewMotion* motion,
        const EngineResources& resources
    ) const;

    // Какие подмеши вид рисует группами (batchDraws): у экземпляров нет
    // прошлой матрицы, поэтому с векторами движения - только неподвижные.
    static BatchFilter batchFilter(const FrameData& frame, const ViewMotion* motion);

private:
    const RenderContext& m_context;
    ErrorMaterial m_error;
};

} // namespace yqlora
