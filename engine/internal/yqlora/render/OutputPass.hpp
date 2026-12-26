#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/PostProcess.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/ToneMapping.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

struct RenderContext;

// Свечение кадра для прохода вывода: текстура BloomPass и его настройки.
struct OutputBloom {
    RenderGraph::TextureId texture = 0;
    Bloom settings{};
};

// Проход вывода: линейная HDR-цель кадра (уже с экспозицией) со свечением
// через тональную компрессию в sRGB итоговой цели (окно или RenderTarget,
// kOutputColorFormat), которую интерфейс показывает как есть. На каждую
// компрессию - свой вариант шейдера: выбор не стоит ветвления в каждом
// пикселе. Свечение складывается здесь же, отдельного прохода по кадру
// ему не нужно.
class YQLORA_API OutputPass {
public:
    explicit OutputPass(const RenderContext& context);
    ~OutputPass();

    // bloom - nullopt: кадр без свечения.
    void addTo(
        RenderGraph& graph,
        RenderGraph::TextureId hdr,
        RenderGraph::TextureId target,
        ToneMapping toneMapping,
        const std::optional<OutputBloom>& bloom = std::nullopt
    ) const;

private:
    struct Variant {
        std::unique_ptr<rhi::Shader> shader;
        std::unique_ptr<rhi::Pipeline> pipeline;
    };

    // По значениям ToneMapping.
    std::vector<Variant> m_variants;
    const RenderContext& m_context;
    std::unique_ptr<rhi::Sampler> m_sampler;
    std::unique_ptr<rhi::Sampler> m_bloomSampler;
};

} // namespace yqlora
