#include "yqlora/render/DepthPrepass.hpp"

#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"

#include <optional>
#include <span>

namespace yqlora {

DepthPrepass::DepthPrepass(const RenderContext& context)
    : m_context(context)
{
}

DepthPrepass::~DepthPrepass() = default;

namespace {

// Мировая матрица подмеша в прошлом кадре вида; новый подмеш - на месте.
const Mat4& previousWorld(const FrameData& frame, const ViewMotion* motion, const DrawItem& item)
{
    const auto index = static_cast<std::size_t>(&item - frame.drawItems.data());

    return motion && index < motion->previousWorlds.size() ? motion->previousWorlds[index] : item.world;
}

} // namespace

BatchFilter DepthPrepass::batchFilter(const FrameData& frame, const ViewMotion* motion)
{
    if (!motion) {
        return {};
    }

    return [&frame, motion](const DrawItem& item) {
        return previousWorld(frame, motion, item) == item.world;
    };
}

void DepthPrepass::draw(
    rhi::CommandList& commands,
    const FrameData& frame,
    const DrawBatches& opaque,
    const ViewMotion* motion,
    const EngineResources& resources
) const
{
    const rhi::Format color = motion ? kVelocityFormat : rhi::Format::None;
    const BufferSlice instances = opaque.instances.empty()
                                      ? BufferSlice{}
                                      : m_context.vertices.push(std::as_bytes(std::span(opaque.instances)));
    const rhi::Pipeline* bound = nullptr;
    std::optional<std::uint32_t> boundSkin;
    for (const DrawBatch& batch : opaque.batches) {
        const DrawItem& item = *batch.item;
        const bool grouped = batch.instanceCount > 0;
        const FrameMaterial* material = &frame.materials[item.material];
        const bool skinned = item.skinCount > 0;
        const MaterialPass pass = meshPass(
            motion ? MaterialPass::Velocity : MaterialPass::DepthPrepass,
            grouped ? MeshVertices::Instanced : meshVerticesOf(item)
        );
        // Без глубины подмеш не нарисовал бы и основной проход: вариант,
        // который не собрался, заменяет вариант материала Error.
        const rhi::Pipeline* pipeline = m_context.pipelines.get(*material, pass, color, kDepthFormat);
        if (!pipeline) {
            material = &m_error.material();
            pipeline = m_context.pipelines.get(*material, pass, color, kDepthFormat);
        }
        if (!pipeline) {
            continue;
        }
        if (pipeline != bound) {
            commands.bindPipeline(*pipeline);
            bindEngineResources(commands, *pipeline->desc().shader, resources);
            bound = pipeline;
            boundSkin.reset();
        }
        const bool overridden = item.overrides != DrawItem::kNoOverrides && material != &m_error.material();
        // Нужен только альфа-тест: о заменах, которые не подходят, уже
        // сказал MeshPass.
        bindMaterial(
            commands,
            m_context,
            *pipeline->desc().shader,
            *material,
            overridden ? &frame.overrides[item.overrides] : nullptr,
            [](std::string_view) {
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
        const ObjectUniforms object = objectUniforms(frame, item, previousWorld(frame, motion, item));
        setUniforms(commands, kObjectBlock, m_context.uniforms.push(object));
        if (skinned && boundSkin != item.skinOffset) {
            setUniforms(commands, kSkinBlock, pushSkinUniforms(m_context.uniforms, frame, item));
            if (motion) {
                setUniforms(
                    commands,
                    kPreviousSkinBlock,
                    pushSkinUniforms(m_context.uniforms, motion->previousSkinMatrices, item)
                );
            }
            boundSkin = item.skinOffset;
        }
        drawItem(commands, m_context.meshes, item);
    }
}

} // namespace yqlora
