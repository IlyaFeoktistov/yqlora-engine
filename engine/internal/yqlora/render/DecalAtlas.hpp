#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/rhi/Device.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

struct RenderContext;

// Слои декалей: поверхность каждого материала декали кадра запечена в слой
// трёх массивов текстур (decal.glsl) - цвет с покрытием, поверхность
// (нормаль, шероховатость, металличность), свечение. Запекается, только
// когда материал, его шейдер или текстуры сменились; слой материала, который
// долго не нужен, отдаётся другому. Сколько бы ни было материалов декалей,
// шейдер поверхности привязывает три массива (decals.glsl).
class YQLORA_API DecalAtlas {
public:
    // Сторона слоя: картинку декали любого размера запекание растягивает в неё.
    static constexpr int kLayerSize = 512;
    static constexpr rhi::Format kColorFormat = rhi::Format::Rgba8Srgb;
    static constexpr rhi::Format kSurfaceFormat = rhi::Format::Rgba8;
    static constexpr rhi::Format kEmissionFormat = rhi::Format::Rgba8Srgb;
    // Слой, которого материал не просил столько кадров, может взять другой.
    static constexpr std::uint64_t kUnusedFramesToKeep = 60;

    explicit DecalAtlas(const RenderContext& context);
    ~DecalAtlas();

    struct Frame {
        RenderGraph::TextureId color = 0;
        RenderGraph::TextureId surface = 0;
        RenderGraph::TextureId emission = 0;
    };

    // Слои декалей кадра: запекает новые и сменившиеся материалы, отдаёт
    // массивы. Без декалей - массивы 1 x 1 из одного слоя.
    Frame addTo(RenderGraph& graph, const FrameData& frame);

    // Слой материала декали material в массивах; nullopt - слоя не хватило
    // (декаль не видна).
    std::optional<int> layerOf(ResourceId material) const;

    const rhi::Sampler& sampler() const
    {
        return *m_sampler;
    }

    // Сколько слоёв запечено за всё время (тесты: неизменный материал не
    // запекается заново).
    std::uint64_t bakes() const
    {
        return m_bakes;
    }

private:
    struct Entry {
        // По нему видно, что материал, шейдер или текстура сменились.
        std::uint64_t key = 0;
        int layer = 0;
        std::uint64_t lastUsedFrame = 0;
    };
    struct Arrays {
        std::unique_ptr<rhi::Texture> color;
        std::unique_ptr<rhi::Texture> surface;
        std::unique_ptr<rhi::Texture> emission;
    };

    Arrays makeArrays(int size, int layers) const;
    // Слой для материала id, которого ещё нет: свободный, давно не нужный
    // или в выросших массивах (тогда все материалы запекаются заново).
    int takeLayer(ResourceId id, std::vector<ResourceId>& dirty);

    const RenderContext& m_context;
    std::unique_ptr<rhi::Sampler> m_sampler;
    Arrays m_arrays;
    Arrays m_none;
    int m_layers = 0;
    std::map<ResourceId, Entry> m_entries;
    std::uint64_t m_frame = 0;
    std::uint64_t m_bakes = 0;
};

} // namespace yqlora
