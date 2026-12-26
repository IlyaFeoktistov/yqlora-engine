#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/ColorGrading.hpp"
#include "yqlora/render/FrameData.hpp"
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

// Что проход вывода складывает с кадром до тональной компрессии: свечение,
// блики и шахты (LensPass) и грязь на объективе поверх всего этого света.
struct OutputEffects {
    std::optional<OutputBloom> bloom{};
    std::optional<RenderGraph::TextureId> flare{};
    std::optional<RenderGraph::TextureId> shafts{};
    // Текстуры кадра (FrameData::postProcessTextures); nullptr - их нет.
    const FrameTexture* dirt = nullptr;
    float dirtIntensity = 0.0f;
    const FrameTexture* starburst = nullptr;
    // Поворот лучей бликов в радианах.
    float starburstAngle = 0.0f;
    // Таблица цветокоррекции (GradingLutTexture); nullptr - без неё.
    const rhi::Texture* gradingLut = nullptr;
};

class YQLORA_API OutputPass {
public:
    explicit OutputPass(const RenderContext& context);
    ~OutputPass();

    void addTo(
        RenderGraph& graph,
        RenderGraph::TextureId hdr,
        RenderGraph::TextureId target,
        ToneMapping toneMapping,
        const OutputEffects& effects = {}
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
    // Таблица, которая цвета не меняет: кадр без цветокоррекции.
    GradingLutTexture m_identityLut;
    std::unique_ptr<rhi::Sampler> m_bloomSampler;
};

} // namespace yqlora
