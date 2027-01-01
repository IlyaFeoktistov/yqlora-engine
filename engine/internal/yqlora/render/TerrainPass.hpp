#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/GpuResourceCache.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/TerrainLayerAtlas.hpp"
#include "yqlora/rhi/Device.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/terrain/TerrainEditing.hpp"
#include "yqlora/terrain/TerrainLod.hpp"

#include <array>
#include <memory>
#include <vector>

namespace yqlora {

struct GpuMesh;
struct RenderContext;

// Раскладка входа экземпляра ландшафта (TerrainInstance) для конвейеров
// шейдеров ландшафта.
YQLORA_API rhi::VertexLayout terrainInstanceLayout();

// Ландшафты кадра: копии их карт в видеопамяти (высоты, дыры, веса) с деревом
// высот для выбора уровней, слои в атласе и отрисовка вида. Каждый ландшафт
// рисуется одной командой: сетка четверти узла, экземпляр на четверть,
// выбранную камерой уровней и пирамидой вида (TerrainLod.hpp).
class YQLORA_API TerrainPass {
public:
    explicit TerrainPass(const RenderContext& context);
    ~TerrainPass();

    TerrainPass(const TerrainPass&) = delete;
    TerrainPass& operator=(const TerrainPass&) = delete;

    // Карты новых и сменившихся ландшафтов кадра - в видеопамять, слои - в
    // атлас. До рисования видов, в записи графа.
    TerrainLayerAtlas::Frame addTo(RenderGraph& graph, const FrameData& frame);

    // Коробка ландшафта i кадра в мире (после addTo): по ней каскады теней
    // охватывают ландшафт.
    Bounds worldBounds(const FrameData& frame, std::size_t i) const;

    // Что и как рисует вид: пирамида отсечения, камера уровней (у теней -
    // камера главного вида, чтобы тень совпала с землёй), маска слоёв, только
    // те, что отбрасывают тень, и векторы движения (nullptr - без них).
    struct View {
        Frustum frustum;
        Vec3 lodCamera{0.0f};
        // Проекция камеры уровней и высота её цели: по ним ошибка формы
        // уровней в пикселях (Terrain::lodError). Где камера, draw ставит
        // сам, из lodCamera.
        TerrainLodView lodView{};
        // Множитель дальностей уровней (TerrainSettings::lodDistance):
        // меньше 1 - грубые уровни ближе к камере уровней.
        float lodRangeScale = 1.0f;
        LayerMask mask = kAllLayers;
        bool shadowCasters = false;
    };

    // Ландшафты кадра проходом pass в открытую цель форматов color и depth.
    void draw(
        rhi::CommandList& commands,
        const FrameData& frame,
        const View& view,
        MaterialPass pass,
        rhi::Format color,
        rhi::Format depth,
        const EngineResources& resources
    );

    const rhi::Sampler& layerSampler() const
    {
        return m_layers.sampler();
    }

    // Кадр показан: отпускает карты ландшафтов, которых давно нет.
    void endFrame()
    {
        m_maps.endFrame();
    }

    // Сколько экземпляров нарисовано последним draw (тесты).
    std::size_t lastInstances() const
    {
        return m_lastInstances;
    }

private:
    struct Maps {
        std::unique_ptr<rhi::Texture> heights;
        std::unique_ptr<rhi::Texture> holes;
        std::array<std::unique_ptr<rhi::Texture>, kTerrainWeightMaps> weights;
        TerrainHeightTree tree;
    };

    // Ревизии, от которых зависят карты: ресурса и правок из кода.
    struct MapsRevision {
        std::uint64_t resource = 0;
        std::uint64_t edits = 0;

        bool operator==(const MapsRevision&) const = default;
    };

    std::unique_ptr<Maps> upload(const TerrainData& data) const;
    // Карты ревизии seen догоняют ландшафт его правками; false - не
    // догнать (другой ресурс, журнал их не помнит), нужны новые.
    bool update(Maps& maps, const MapsRevision& seen, const TerrainDrawItem& terrain) const;
    void write(Maps& maps, const TerrainData& data, TerrainMapKind map, const TerrainRegion& region) const;

    const RenderContext& m_context;
    TerrainLayerAtlas m_layers;
    std::unique_ptr<GpuMesh> m_grid;
    std::unique_ptr<rhi::Sampler> m_mapSampler;
    // По узлу ландшафта: у каждого свои правки из кода.
    GpuResourceCache<Maps, MapsRevision> m_maps;
    // Карты ландшафтов кадра по порядку frame.terrains (после addTo).
    std::vector<const Maps*> m_frameMaps;
    std::vector<TerrainInstance> m_instances;
    std::size_t m_lastInstances = 0;
};

} // namespace yqlora
