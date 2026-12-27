#include "yqlora/render/DepthPrepass.hpp"

#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"

#include <optional>

namespace yqlora {

DepthPrepass::DepthPrepass(const RenderContext& context)
    : m_context(context)
{
}

DepthPrepass::~DepthPrepass() = default;

void DepthPrepass::draw(
    rhi::CommandList& commands,
    const FrameData& frame,
    std::span<const DrawItem* const> opaque,
    const ViewMotion* motion,
    const EngineResources& resources
) const
{
    const rhi::Format color = motion ? kVelocityFormat : rhi::Format::None;
    const rhi::Pipeline* bound = nullptr;
    std::optional<std::uint32_t> boundSkin;
    for (const DrawItem* item : opaque) {
        const FrameMaterial* material = &frame.materials[item->material];
        const bool skinned = item->skinCount > 0;
        const MaterialPass pass = motion ? (skinned ? MaterialPass::SkinnedVelocity : MaterialPass::Velocity)
                                         : (skinned ? MaterialPass::SkinnedDepthPrepass : MaterialPass::DepthPrepass);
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
        const bool overridden = item->overrides != DrawItem::kNoOverrides && material != &m_error.material();
        // Нужен только альфа-тест: о заменах, которые не подходят, уже
        // сказал MeshPass.
        bindMaterial(
            commands,
            m_context,
            *pipeline->desc().shader,
            *material,
            overridden ? &frame.overrides[item->overrides] : nullptr,
            [](std::string_view) {
            }
        );
        const auto index = static_cast<std::size_t>(item - frame.drawItems.data());
        const bool known = motion && index < motion->previousWorlds.size();
        const ObjectUniforms object{
            .model = item->world,
            .normalMatrix = Mat4(glm::transpose(glm::inverse(Mat3(item->world)))),
            .previousModel = known ? motion->previousWorlds[index] : item->world,
            .receiveShadows = item->receiveShadows ? 1 : 0,
        };
        setUniforms(commands, kObjectBlock, m_context.uniforms.push(object));
        if (skinned && boundSkin != item->skinOffset) {
            setUniforms(commands, kSkinBlock, pushSkinUniforms(m_context.uniforms, frame, *item));
            if (motion) {
                setUniforms(
                    commands,
                    kPreviousSkinBlock,
                    pushSkinUniforms(m_context.uniforms, motion->previousSkinMatrices, *item)
                );
            }
            boundSkin = item->skinOffset;
        }
        drawMesh(commands, m_context.meshes.get(*item), item->firstIndex, item->indexCount);
    }
}

} // namespace yqlora
