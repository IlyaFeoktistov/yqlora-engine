#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace yqlora {

class TerrainPass;

class MeshPass;
struct RenderContext;

// Живое глобальное освещение (gi.glsl): сетка проб объёма GI кадра. Атласы
// проб живут между кадрами, по объёму. За кадр обновляются
// GiVolumeData::probesPerFrame проб, ближние к камере и давно не
// обновлённые первыми: проба снимает куб сцены вокруг себя (грани рядом в
// одной текстуре, одним проходом без предпрохода), освещённой светом
// кадра и, при многократном отражении, прошлыми пробами; потом
// post/gi_integrate.frag сворачивает куб в её плитки освещённости и
// расстояний.
class YQLORA_API GiPass {
public:
    static constexpr int kIrradianceTile = 8;
    static constexpr int kDistanceTile = 16;
    static constexpr int kFaceSize = 32;
    static constexpr int kSamples = 256;
    static constexpr rhi::Format kIrradianceFormat = rhi::Format::Rgba16Float;
    static constexpr rhi::Format kDistanceFormat = rhi::Format::Rg16Float;

    GiPass(const RenderContext& context, MeshPass& meshes, TerrainPass& terrains);
    ~GiPass();

    struct Textures {
        RenderGraph::TextureId irradiance = 0;
        RenderGraph::TextureId distance = 0;
    };

    // Что захвату проб нужно от кадра: значения блока Frame, ресурсы движка
    // первого вида (тени, свет неба) и их текстуры в графе - с затенением
    // окружением и туманом "без них".
    struct FrameInputs {
        const FrameData& frame;
        const FrameUniforms& frameValues;
        EngineResources resources;
        EngineTextureIds textures;
    };

    // Атласы проб кадра и проходы, которые обновляют часть проб.
    Textures addTo(RenderGraph& graph, const FrameInputs& inputs);

    // Атласы без проб: GI нет.
    Textures addNone(RenderGraph& graph) const;

    // Есть ли GI в кадре: сетка есть, и её свет не нулевой.
    static bool active(const std::optional<GiVolumeData>& gi);

    // Поля блока Frame для сетки gi (GI нет - пустые).
    static void fillUniforms(const std::optional<GiVolumeData>& gi, FrameUniforms& values);

    const rhi::Sampler& sampler() const
    {
        return *m_linear;
    }

    // Сколько проб обновлено за всё время (тесты бюджета).
    std::uint64_t updates() const
    {
        return m_updates;
    }

private:
    struct Volume {
        IVec3 counts{0};
        std::unique_ptr<rhi::Texture> irradiance;
        std::unique_ptr<rhi::Texture> distance;
        // Кадр последнего снимка каждой пробы; kNever - не снята.
        std::vector<std::uint64_t> updated;
        bool cleared = false;
        // Доля пробы, накопленная к пересъёмке по кругу (refreshSeconds).
        float credit = 0.0f;
    };

    Volume& volumeFor(const GiVolumeData& gi);
    std::vector<int> pickProbes(const GiVolumeData& gi, Volume& volume, const Vec3& camera, float deltaTime) const;

    const RenderContext& m_context;
    MeshPass& m_meshes;
    TerrainPass& m_terrains;
    // Свёртка в плитки освещённости и в плитки расстояний (свой формат).
    FullscreenProgram m_integrate;
    FullscreenProgram m_integrateDistances;
    std::unique_ptr<rhi::Sampler> m_linear;
    std::unique_ptr<rhi::Sampler> m_nearest;
    // Экспозиция 1: пробы копят свет в нитах, а не на экране.
    std::unique_ptr<rhi::Texture> m_unitExposure;
    std::unique_ptr<rhi::Texture> m_noIrradiance;
    std::unique_ptr<rhi::Texture> m_noDistance;
    std::map<NodeId, Volume> m_volumes;
    std::uint64_t m_frame = 0;
    std::uint64_t m_updates = 0;
};

} // namespace yqlora
