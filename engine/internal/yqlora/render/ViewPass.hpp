#pragma once

#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/UniformRing.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace yqlora {

class GpuMaterialCache;
class GpuMeshCache;
class GpuTextureCache;
class PipelineCache;

// Что рендерер даёт проходам, в том числе чужим: устройство, uniform-данные
// кадра, меши и материалы в видеопамяти. Шейдеры движка - готовые
// (engineProgram), свои проход компилирует сам.
struct RenderContext {
    rhi::Device& device;
    UniformRing& uniforms;
    // Вершины, которые меняются каждый кадр.
    BufferRing& vertices;
    GpuMeshCache& meshes;
    // Материалы: текстуры, блоки Material и конвейеры.
    GpuTextureCache& textures;
    GpuMaterialCache& materials;
    PipelineCache& pipelines;
    // Проходы графа меряются зонами времени видеокарты (статистика открыта).
    bool gpuZones = false;
    // Объекты, которые виды кадра нарисовали и отсекли (Prepare), с
    // прошлого Renderer::collectStats.
    mutable std::uint32_t objectsDrawn = 0;
    mutable std::uint32_t objectsCulled = 0;
};

// Вид кадра, каким его видит дополнительный проход.
struct ViewPassInput {
    const FrameData& frame;
    const ViewData& view;
    // Что вид рисует, в порядке Prepare.
    std::span<const DrawItem* const> visible;
    UniformSlice viewUniforms;
    // Цвет и глубина, куда нарисован вид.
    RenderGraph::TextureId color = 0;
    RenderGraph::TextureId depth = 0;
    // Векторы движения кадра (DepthPrepass), если кадр сглаживается TAA.
    std::optional<RenderGraph::TextureId> velocity{};
};

// Проход, который владелец вида добавляет к нему (ViewData::passes):
// например, сетка и контур выделения редактора. Проход держит свои данные
// сам, движок только добавляет его в граф после сцены вида. Живёт, пока
// жив рендерер, на котором создан.
class ViewPass {
public:
    virtual ~ViewPass() = default;

    virtual void addTo(RenderGraph& graph, const ViewPassInput& input) = 0;
};

} // namespace yqlora
