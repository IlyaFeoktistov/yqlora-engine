#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/rhi/CommandList.hpp"
#include "yqlora/rhi/Pipeline.hpp"

#include <optional>
#include <vector>

namespace yqlora {

// Ресурсы движка в наборах кадра и вида (uniforms.glsl, atmosphere.glsl):
// блоки Frame, Atmosphere, View и таблицы атмосферы. Пустой слайс или
// nullptr - этого ресурса нет у того, кто привязывает.
struct EngineResources {
    UniformSlice frame{};
    UniformSlice atmosphere{};
    UniformSlice view{};
    const rhi::Texture* transmittance = nullptr;
    const rhi::Texture* skyView = nullptr;
    const rhi::Texture* aerialPerspective = nullptr;
    // Линейный, по краю: таблицы читаются между текселями и без повтора.
    const rhi::Sampler* lutSampler = nullptr;
    // Свет неба (EnvironmentLighting) и его сэмплер: линейный, с мипами.
    const rhi::Texture* ambientHarmonics = nullptr;
    const rhi::Texture* environmentSpecular = nullptr;
    const rhi::Texture* environmentBrdf = nullptr;
    const rhi::Sampler* environmentSampler = nullptr;
    // Тени вида (ShadowPass): блок Shadows, карты и их сэмплеры - со
    // сравнением и глубина как есть.
    UniformSlice shadows{};
    const rhi::Texture* shadowCascades = nullptr;
    const rhi::Texture* shadowAtlas = nullptr;
    const rhi::Sampler* shadowCompareSampler = nullptr;
    const rhi::Sampler* shadowDepthSampler = nullptr;
    // Экспозиция вида (ExposurePass) и её сэмплер: ближайший, без мипов.
    const rhi::Texture* exposure = nullptr;
    const rhi::Sampler* exposureSampler = nullptr;
    // Затенение окружением вида (AmbientOcclusionPass); читается по
    // текселям, сэмплер - ближайший.
    const rhi::Texture* ambientOcclusion = nullptr;
    const rhi::Sampler* ambientOcclusionSampler = nullptr;
    // Объёмный туман вида (VolumetricFogPass); сэмплер линейный, по краю.
    const rhi::Texture* volumetricFog = nullptr;
    const rhi::Sampler* volumetricFogSampler = nullptr;
    // Шум облаков (сэмплер с повтором) и облака вида (по краю).
    const rhi::Texture* cloudShape = nullptr;
    const rhi::Texture* cloudDetail = nullptr;
    const rhi::Sampler* cloudNoiseSampler = nullptr;
    const rhi::Texture* clouds = nullptr;
    const rhi::Sampler* cloudsSampler = nullptr;
    // Карта тени облаков (сэмплер по краю, линейный - как у облаков вида).
    const rhi::Texture* cloudShadow = nullptr;
    // Атласы проб GI и их сэмплер (линейный, по краю).
    const rhi::Texture* giIrradiance = nullptr;
    const rhi::Texture* giDistance = nullptr;
    const rhi::Sampler* giSampler = nullptr;
    // Экранное GI вида и расстояния до поверхностей (по текселям).
    const rhi::Texture* screenGi = nullptr;
    const rhi::Texture* surfaceDistance = nullptr;
    const rhi::Sampler* screenGiSampler = nullptr;
    // Декали кадра и их сетка (DecalTable) со своим сэмплером (ближайший),
    // слои картинок и их сэмплер (линейный, с мипами).
    const rhi::Texture* decalTable = nullptr;
    const rhi::Texture* decalGrid = nullptr;
    const rhi::Sampler* decalTableSampler = nullptr;
    const rhi::Texture* decalColor = nullptr;
    const rhi::Texture* decalSurface = nullptr;
    const rhi::Texture* decalEmission = nullptr;
    const rhi::Sampler* decalSampler = nullptr;
    // Слои ландшафтов (TerrainLayerAtlas) и их сэмплер (линейный, с мипами, с повтором).
    const rhi::Texture* terrainAlbedo = nullptr;
    const rhi::Texture* terrainNormal = nullptr;
    const rhi::Texture* terrainMask = nullptr;
    const rhi::Sampler* terrainSampler = nullptr;
};

// Текстуры движка в графе кадра; nullopt - этой текстуры нет.
struct EngineTextureIds {
    std::optional<RenderGraph::TextureId> transmittance{};
    std::optional<RenderGraph::TextureId> skyView{};
    std::optional<RenderGraph::TextureId> aerialPerspective{};
    std::optional<RenderGraph::TextureId> ambientHarmonics{};
    std::optional<RenderGraph::TextureId> environmentSpecular{};
    std::optional<RenderGraph::TextureId> environmentBrdf{};
    std::optional<RenderGraph::TextureId> shadowCascades{};
    std::optional<RenderGraph::TextureId> shadowAtlas{};
    std::optional<RenderGraph::TextureId> exposure{};
    std::optional<RenderGraph::TextureId> ambientOcclusion{};
    std::optional<RenderGraph::TextureId> volumetricFog{};
    std::optional<RenderGraph::TextureId> cloudShape{};
    std::optional<RenderGraph::TextureId> cloudDetail{};
    std::optional<RenderGraph::TextureId> clouds{};
    std::optional<RenderGraph::TextureId> cloudShadow{};
    std::optional<RenderGraph::TextureId> giIrradiance{};
    std::optional<RenderGraph::TextureId> giDistance{};
    std::optional<RenderGraph::TextureId> screenGi{};
    std::optional<RenderGraph::TextureId> surfaceDistance{};
    std::optional<RenderGraph::TextureId> decalTable{};
    std::optional<RenderGraph::TextureId> decalGrid{};
    std::optional<RenderGraph::TextureId> decalColor{};
    std::optional<RenderGraph::TextureId> decalSurface{};
    std::optional<RenderGraph::TextureId> decalEmission{};
    std::optional<RenderGraph::TextureId> terrainAlbedo{};
    std::optional<RenderGraph::TextureId> terrainNormal{};
    std::optional<RenderGraph::TextureId> terrainMask{};

    // Что из них есть: читает проход, который их привязывает.
    YQLORA_API std::vector<RenderGraph::TextureId> reads() const;
};

// resources с текстурами ids из графа: только внутри record прохода, когда
// текстуры графа уже есть.
YQLORA_API EngineResources
withTextures(EngineResources resources, const RenderGraph& graph, const EngineTextureIds& ids);

// Задаёт привязанному конвейеру с шейдером shader те ресурсы движка,
// которые шейдер объявил: шейдеру без атмосферы её таблицы не нужны.
YQLORA_API void bindEngineResources(
    rhi::CommandList& commands,
    const rhi::Shader& shader,
    const EngineResources& resources
);

} // namespace yqlora
