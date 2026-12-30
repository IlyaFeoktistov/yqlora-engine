#include "yqlora/render/MeshPass.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <optional>
#include <span>

namespace yqlora {

MeshPass::MeshPass(const RenderContext& context)
    : m_context(context)
{
}

MeshPass::~MeshPass() = default;

void MeshPass::draw(
    rhi::CommandList& commands,
    const FrameData& frame,
    const DrawBatches& draws,
    const EngineResources& resources,
    Depth depth
)
{
    const BufferSlice instances = draws.instances.empty()
                                      ? BufferSlice{}
                                      : m_context.vertices.push(std::as_bytes(std::span(draws.instances)));
    const rhi::Pipeline* bound = nullptr;
    std::optional<std::uint32_t> boundSkin;
    for (const DrawBatch& batch : draws.batches) {
        const DrawItem& item = *batch.item;
        const bool grouped = batch.instanceCount > 0;
        const FrameMaterial* material = &frame.materials[item.material];
        const bool skinned = item.skinCount > 0;
        const MaterialPass pass = meshPass(
            depth == Depth::Written ? MaterialPass::DepthWritingSurface : MaterialPass::Surface,
            grouped ? MeshVertices::Instanced : meshVerticesOf(item)
        );
        const rhi::Pipeline* pipeline = m_context.pipelines.get(*material, pass, kHdrColorFormat, kDepthFormat);
        if (!pipeline) {
            material = &m_error.material();
            pipeline = m_context.pipelines.get(*material, pass, kHdrColorFormat, kDepthFormat);
        }
        if (!pipeline) {
            continue;
        }
        if (pipeline != bound) {
            commands.bindPipeline(*pipeline);
            bindEngineResources(commands, *pipeline->desc().shader, resources);
            bound = pipeline;
        }

        const bool overridden = item.overrides != DrawItem::kNoOverrides && material != &m_error.material();
        bindMaterial(
            commands,
            m_context,
            *pipeline->desc().shader,
            *material,
            overridden ? &frame.overrides[item.overrides] : nullptr,
            [&](std::string_view name) {
                if (m_reportedOverrides.emplace(material->shaderId, std::string(name)).second) {
                    log::warn(
                        "Material override '{}' does not fit shader '{}' and is skipped",
                        name,
                        material->shader->desc.name
                    );
                }
            }
        );

        if (grouped) {
            setUniforms(commands, kObjectBlock, m_context.uniforms.push(batchObjectUniforms(item)));
            drawItemInstances(
                commands,
                m_context.meshes,
                item,
                *instances.buffer,
                instances.offset + batch.firstInstance * sizeof(MeshInstance),
                batch.instanceCount
            );
            continue;
        }
        setUniforms(commands, kObjectBlock, m_context.uniforms.push(objectUniforms(frame, item, item.world)));
        // Матрицы костей скина - одни на все его подмеши.
        if (skinned && boundSkin != item.skinOffset) {
            setUniforms(commands, kSkinBlock, pushSkinUniforms(m_context.uniforms, frame, item));
            boundSkin = item.skinOffset;
        }
        drawItem(commands, m_context.meshes, item);
    }
}

} // namespace yqlora
