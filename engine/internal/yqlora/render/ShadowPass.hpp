#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/DrawBatches.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/ShadowCascades.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

struct RenderContext;
class TerrainPass;

// Карты теней кадра в графе (shadows.glsl читает их): атлас точечных и
// прожекторов - один на кадр, карта каскадов солнца - на вид, потому что
// каскады следуют за его камерой. Проходы - только глубина, до вида, по
// области вывода на каскад и плитку; рисуются непрозрачные меши с
// castShadows, каждый лишь в те карты, чью пирамиду задевает. Меш с
// альфа-тестом (kAlphaCutoffField больше 0) рисуется вариантом глубины
// шейдера своего материала и отбрасывает тень своей формы, остальные -
// общим шейдером глубины. Без теней
// карта - 1 x 1, стёртая в "свет доходит": шейдеры освещения всегда
// получают обе.
class YQLORA_API ShadowPass {
public:
    // Сдвиг глубины по наклону треугольника: на скользящих поверхностях
    // постоянного смещения шейдера не хватает. Остальное - Light3D::shadowBias.
    static constexpr rhi::DepthBias kDepthBias{.constant = 1.0f, .slope = 1.5f};
    static constexpr rhi::Format kFormat = rhi::Format::Depth32Float;

    // Ландшафты кадра отбрасывают тень проходом terrains: уровни по камере
    // главного вида, отсечение - пирамидой карты. screenHeight у add* -
    // высота цели главного вида в пикселях: по ней ошибка формы уровней.
    ShadowPass(const RenderContext& context, TerrainPass& terrains);
    ~ShadowPass();

    ShadowPass(const ShadowPass&) = delete;
    ShadowPass& operator=(const ShadowPass&) = delete;

    // Атлас плиток FrameData::shadowTiles.
    RenderGraph::TextureId addAtlas(RenderGraph& graph, const FrameData& frame, int screenHeight);

    // Каскады солнца для камеры вида; cascades получает их (пусто - солнце
    // без теней).
    RenderGraph::TextureId addCascades(
        RenderGraph& graph,
        const FrameData& frame,
        const ViewData& view,
        int screenHeight,
        std::vector<ShadowCascade>& cascades
    );

    // Сравнение глубины с линейным фильтром (shadowCascades, shadowAtlas).
    const rhi::Sampler& compareSampler() const
    {
        return *m_compareSampler;
    }

    // Глубина как есть, ближайший тексель (поиск заслоняющих).
    const rhi::Sampler& depthSampler() const
    {
        return *m_depthSampler;
    }

private:
    struct Region {
        Mat4 viewProjection;
        rhi::Viewport viewport;
    };

    // Вызовы области карты: сплошные - общим шейдером глубины, с
    // альфа-тестом - вариантом глубины своего материала.
    struct Casters {
        DrawBatches solid;
        DrawBatches tested;
    };

    // Вызовы casters (solid или tested) в карту; view - блок View карты:
    // ставится заново с каждым конвейером.
    void drawCasters(
        rhi::CommandList& commands,
        const DrawBatches& casters,
        bool tested,
        const UniformSlice& view,
        const FrameData& frame
    );

    RenderGraph::TextureId addMap(
        RenderGraph& graph,
        const FrameData& frame,
        const char* name,
        int size,
        int screenHeight,
        std::vector<Region> regions
    );

    const RenderContext& m_context;
    TerrainPass& m_terrains;
    std::unique_ptr<rhi::Shader> m_shader;
    std::unique_ptr<rhi::Pipeline> m_pipeline;
    // Та же глубина для меша со скином.
    std::unique_ptr<rhi::Shader> m_skinnedShader;
    std::unique_ptr<rhi::Pipeline> m_skinnedPipeline;
    // И для меша экземплярами.
    std::unique_ptr<rhi::Shader> m_instancedShader;
    std::unique_ptr<rhi::Pipeline> m_instancedPipeline;
    // Конвейер, привязанный последним в записи прохода.
    const rhi::Pipeline* m_bound = nullptr;
    // Скин (DrawItem::skinOffset), чьи матрицы костей привязаны последними.
    std::optional<std::uint32_t> m_boundSkin;
    std::unique_ptr<rhi::Sampler> m_compareSampler;
    std::unique_ptr<rhi::Sampler> m_depthSampler;
};

} // namespace yqlora
