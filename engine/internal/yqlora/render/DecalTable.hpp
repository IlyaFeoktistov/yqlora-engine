#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <cstdint>
#include <memory>

namespace yqlora {

struct RenderContext;
class DecalAtlas;

// Декали кадра и их сетка (DecalGrid) в текстурах, которые читает
// decals.glsl: таблица - по kDecalTexels целых на декаль (оси коробки,
// непрозрачность и слой картинки, что декаль меняет, её слои), сетка -
// DecalGridData::cells как есть. Таблица пишется каждый кадр (декали
// гаснут и едут), сетка - когда она сменилась. Текстуры растут вдвое,
// когда декалей или номеров больше, чем в них влезает.
class YQLORA_API DecalTable {
public:
    // Целых (uvec4) на декаль и декалей в строке таблицы; повторяют
    // decals.glsl.
    static constexpr int kDecalTexels = 6;
    static constexpr int kDecalsPerRow = 128;
    static constexpr rhi::Format kTableFormat = rhi::Format::Rgba32Uint;
    static constexpr rhi::Format kGridFormat = rhi::Format::R32Uint;

    explicit DecalTable(const RenderContext& context);
    ~DecalTable();

    struct Frame {
        RenderGraph::TextureId table = 0;
        RenderGraph::TextureId grid = 0;
    };

    // Таблица и сетка декалей frame; слои картинок - из atlas (его addTo
    // в этом кадре уже прошёл).
    Frame addTo(RenderGraph& graph, const FrameData& frame, const DecalAtlas& atlas);

    // Читать таблицу и сетку - только ближайшим, без мипов (целые).
    const rhi::Sampler& sampler() const
    {
        return *m_sampler;
    }

    // Сколько раз сетка загружалась на видеокарту (тесты: неподвижные
    // декали не загружают её каждый кадр).
    std::uint64_t gridUploads() const
    {
        return m_gridUploads;
    }

private:
    const RenderContext& m_context;
    std::unique_ptr<rhi::Sampler> m_sampler;
    std::unique_ptr<rhi::Texture> m_table;
    std::unique_ptr<rhi::Texture> m_grid;
    std::uint64_t m_gridKey = 0;
    bool m_gridLoaded = false;
    std::uint64_t m_gridUploads = 0;
};

} // namespace yqlora
