#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <string_view>

namespace yqlora {

class HistoryTextures;
struct RenderContext;

// Облака неба вида. Шум облаков (post/cloud_noise.frag) - две объёмные
// текстуры, которые рисуются один раз, срез за проход. Облака рисует
// вариант облаков шейдера неба (clouds.glsl) в цель в половине разрешения
// кадра, затем post/clouds_resolve.frag смешивает их с прошлыми кадрами
// (история вида). Итог небо кладёт поверх себя через kCloudsSlot.
class YQLORA_API CloudsPass {
public:
    static constexpr rhi::Format kCloudsFormat = rhi::Format::Rgba16Float;
    static constexpr int kShapeSize = 128;
    static constexpr int kDetailSize = 64;
    // Во сколько раз цель облаков меньше кадра по стороне.
    static constexpr int kScale = 2;
    // Карта тени облаков: текселей по стороне и сторона квадрата земли вокруг
    // камеры, метры (около 30 м на тексель - мельче облака не бывают).
    static constexpr int kShadowSize = 256;
    static constexpr float kShadowArea = 8000.0f;
    static constexpr rhi::Format kShadowFormat = rhi::Format::R8;
    // Поля материала неба, которые читает движок: включены ли облака, их
    // покрытие и скорость ветра.
    static constexpr std::string_view kCloudsField = "clouds";
    static constexpr std::string_view kCoverageField = "cloudCoverage";
    static constexpr std::string_view kWindSpeedField = "windSpeed";

    CloudsPass(const RenderContext& context, HistoryTextures& history);
    ~CloudsPass();

    struct Noise {
        RenderGraph::TextureId shape = 0;
        RenderGraph::TextureId detail = 0;
    };

    // Текстуры шума в графе; в первый раз - и проходы, которые их рисуют.
    Noise addNoise(RenderGraph& graph);

    // Что проходу облаков нужно от вида.
    struct ViewInputs {
        const FrameData& frame;
        const ViewData& view;
        const ViewMotion& motion;
        // Цель кадра: с камерой вида она находит историю облаков.
        const void* target = nullptr;
        IVec2 frameSize{0};
        // Ресурсы движка вида (с шумом облаков) и их текстуры в графе.
        EngineResources resources;
        EngineTextureIds textures;
    };

    RenderGraph::TextureId addTo(RenderGraph& graph, const ViewInputs& inputs) const;

    // Текстура вида без облаков.
    RenderGraph::TextureId addNone(RenderGraph& graph) const;

    // Карта тени облаков кадра над квадратом shadowArea(frame); resources -
    // ресурсы движка первого вида с шумом облаков.
    RenderGraph::TextureId addShadow(
        RenderGraph& graph,
        const FrameData& frame,
        const EngineResources& resources,
        const EngineTextureIds& textures
    ) const;

    // Карта без тени: солнце проходит везде.
    RenderGraph::TextureId addNoShadow(RenderGraph& graph) const;

    // Квадрат земли карты тени для блока Frame (FrameUniforms::cloudShadow):
    // вокруг камеры первого вида, середина - по текселям карты, чтобы тень
    // не дрожала, когда камера идёт.
    static Vec4 shadowArea(const FrameData& frame);

    // Нужен ли кадру шум облаков: их рисует небо вида или свет неба.
    static bool needsNoise(const FrameData& frame);

    // Рисует ли материал неба облака: у шейдера есть их вариант, облака
    // включены и покрытие больше нуля.
    static bool drawsClouds(const FrameMaterial& material, const FrameOverrides* overrides);

    // Рисует ли небо кадра облака: у шейдера неба есть их вариант, а у
    // материала включено поле kCloudsField.
    static bool active(const FrameData& frame);

    const rhi::Sampler& noiseSampler() const
    {
        return *m_repeat;
    }

    const rhi::Sampler& cloudsSampler() const
    {
        return *m_linear;
    }

private:
    const RenderContext& m_context;
    HistoryTextures& m_history;
    FullscreenProgram m_noise;
    FullscreenProgram m_resolve;
    std::unique_ptr<rhi::Sampler> m_repeat;
    std::unique_ptr<rhi::Sampler> m_linear;
    std::unique_ptr<rhi::Texture> m_shape;
    std::unique_ptr<rhi::Texture> m_detail;
    bool m_noiseDrawn = false;
    // 1 x 1: облаков нет, небо проходит целиком.
    std::unique_ptr<rhi::Texture> m_none;
    // 1 x 1: тени облаков нет.
    std::unique_ptr<rhi::Texture> m_noShadow;
};

} // namespace yqlora
