#include "yqlora/render/ParticlePass.hpp"

#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"

#include <algorithm>
#include <numeric>

namespace yqlora {

namespace {

// Квадрат частицы - два треугольника из gl_VertexID (particles.glsl).
constexpr std::uint32_t kQuadVertices = 6;

} // namespace

ParticlePass::ParticlePass(const RenderContext& context)
    : m_context(context)
{
}

std::span<const ParticleInstance> ParticlePass::instancesOf(
    const FrameData& frame,
    const ParticleDrawItem& item,
    bool sorted,
    const Vec3& cameraPosition
)
{
    const std::span<const ParticleInstance> instances(
        frame.particleInstances.data() + item.firstInstance,
        item.instanceCount
    );
    if (!sorted) {
        return instances;
    }
    m_distances.resize(instances.size());
    for (std::size_t i = 0; i < instances.size(); ++i) {
        const Vec3 world = Vec3(item.model * Vec4(Vec3(instances[i].positionSize), 1.0f));
        const Vec3 offset = world - cameraPosition;
        m_distances[i] = glm::dot(offset, offset);
    }
    m_order.resize(instances.size());
    std::iota(m_order.begin(), m_order.end(), 0u);
    std::ranges::stable_sort(m_order, [&](std::uint32_t a, std::uint32_t b) {
        return m_distances[a] > m_distances[b];
    });
    m_sorted.resize(instances.size());
    for (std::size_t i = 0; i < m_order.size(); ++i) {
        m_sorted[i] = instances[m_order[i]];
    }

    return m_sorted;
}

void ParticlePass::draw(
    rhi::CommandList& commands,
    const FrameData& frame,
    std::span<const ParticleDrawItem* const> visible,
    const EngineResources& resources,
    const Vec3& cameraPosition
)
{
    for (const ParticleDrawItem* item : visible) {
        const FrameMaterial& material = frame.materials[item->material];
        const bool mesh = item->render == ParticleRender::Mesh;
        const rhi::Pipeline* pipeline = m_context.pipelines.get(
            material,
            mesh ? MaterialPass::ParticleMesh : MaterialPass::Particle,
            kHdrColorFormat,
            kDepthFormat
        );
        if (!pipeline || item->instanceCount == 0 || (mesh && !item->mesh)) {
            continue;
        }
        commands.bindPipeline(*pipeline);
        bindEngineResources(commands, *pipeline->desc().shader, resources);
        const FrameOverrides* overrides = item->overrides < frame.overrides.size() ? &frame.overrides[item->overrides]
                                                                                   : nullptr;
        bindMaterial(commands, m_context, *pipeline->desc().shader, material, overrides);
        const ParticleUniforms particles{
            .model = item->model,
            .sheetGrid = item->sheetGrid,
            .stretch = item->stretch,
            .mode = static_cast<int>(item->render),
        };
        setUniforms(commands, kParticlesBlock, m_context.uniforms.push(particles));
        const bool sorted = material.data->blend == MaterialBlend::Transparent;
        const BufferSlice instances = m_context.vertices.push(
            std::as_bytes(instancesOf(frame, *item, sorted, cameraPosition))
        );
        commands.setInstanceBuffer(*instances.buffer, instances.offset);
        if (mesh) {
            const GpuMesh& gpu = m_context.meshes.get(item->meshId, item->meshRevision, *item->mesh);
            commands.setVertexBuffer(*gpu.vertices);
            commands.setIndexBuffer(*gpu.indices);
            // Только основной уровень: индексы уровней детализации лежат за ним.
            commands.drawIndexedInstanced(static_cast<std::uint32_t>(item->mesh->indices.size()), item->instanceCount);
        } else {
            commands.drawInstanced(kQuadVertices, item->instanceCount);
        }
    }
}

} // namespace yqlora
