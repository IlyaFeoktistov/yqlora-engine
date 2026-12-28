#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace yqlora {

struct RenderContext;

// Слои ландшафтов кадра: текстуры каждого слоя (.yterrainlayer) запечены в
// слой трёх массивов (terrain.glsl) - цвет, нормали, маска. Массивы общие
// для всех ландшафтов: слой, которым пользуются соседние ландшафты, лежит
// один раз. Запекается, только когда слой или его текстуры сменились; слой,
// который долго не нужен, отдаётся другому.
class YQLORA_API TerrainLayerAtlas {
public:
    // Сторона слоя: текстуру любого размера запекание растягивает в неё.
    static constexpr int kLayerSize = 1024;
    static constexpr rhi::Format kAlbedoFormat = rhi::Format::Rgba8Srgb;
    static constexpr rhi::Format kNormalFormat = rhi::Format::Rgba8;
    static constexpr rhi::Format kMaskFormat = rhi::Format::Rgba8;
    // Слой, которого не просили столько кадров, может взять другой.
    static constexpr std::uint64_t kUnusedFramesToKeep = 60;

    explicit TerrainLayerAtlas(const RenderContext& context);
    ~TerrainLayerAtlas();

    struct Frame {
        RenderGraph::TextureId albedo = 0;
        RenderGraph::TextureId normal = 0;
        RenderGraph::TextureId mask = 0;
    };

    // Слои ландшафтов кадра: запекает новые и сменившиеся. Без ландшафтов -
    // массивы 1 x 1 из одного слоя.
    Frame addTo(RenderGraph& graph, const FrameData& frame);

    // Слой атласа ресурса слоя id после addTo; -1 - слоя нет (пустая ссылка
    // или не хватило места).
    int layerOf(ResourceId id) const;

    const rhi::Sampler& sampler() const
    {
        return *m_sampler;
    }

    // Сколько слоёв запечено за всё время (тесты).
    std::uint64_t bakes() const
    {
        return m_bakes;
    }

private:
    struct Entry {
        std::uint64_t key = 0;
        int layer = 0;
        std::uint64_t lastUsedFrame = 0;
    };
    struct Arrays {
        std::unique_ptr<rhi::Texture> albedo;
        std::unique_ptr<rhi::Texture> normal;
        std::unique_ptr<rhi::Texture> mask;
    };

    Arrays makeArrays(int size, int layers) const;
    int takeLayer(ResourceId id, std::vector<ResourceId>& dirty);

    const RenderContext& m_context;
    std::unique_ptr<rhi::Sampler> m_sampler;
    FullscreenProgram m_albedoBake;
    FullscreenProgram m_normalBake;
    FullscreenProgram m_maskBake;
    Arrays m_arrays;
    Arrays m_none;
    int m_layers = 0;
    std::map<ResourceId, Entry> m_entries;
    std::uint64_t m_frame = 0;
    std::uint64_t m_bakes = 0;
};

} // namespace yqlora
