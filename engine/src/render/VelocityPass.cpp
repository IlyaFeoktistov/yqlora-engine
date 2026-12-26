#include "yqlora/render/VelocityPass.hpp"

#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"

#include <optional>

namespace yqlora {

VelocityPass::VelocityPass(const RenderContext& context)
    : m_context(context)
{
}

VelocityPass::~VelocityPass() = default;

void VelocityPass::draw(
    rhi::CommandList& commands,
    const FrameData& frame,
    std::span<const DrawItem* const> opaque,
    const ViewMotion& motion,
    const EngineResources& resources
) const
{
    const rhi::Pipeline* bound = nullptr;
    std::optional<std::uint32_t> boundSkin;
    for (const DrawItem* item : opaque) {
        const FrameMaterial& material = frame.materials[item->material];
        const bool skinned = item->skinCount > 0;
        const MaterialPass pass = skinned ? MaterialPass::SkinnedVelocity : MaterialPass::Velocity;
        // Материал без варианта векторов (шейдер не собрался) пропускается:
        // там TAA считает сдвиг по камере, как у неба.
        const rhi::Pipeline* pipeline = m_context.pipelines.get(material, pass, kVelocityFormat, kDepthFormat);
        if (!pipeline) {
            continue;
        }
        if (pipeline != bound) {
            commands.bindPipeline(*pipeline);
            bindEngineResources(commands, *pipeline->desc().shader, resources);
            bound = pipeline;
            boundSkin.reset();
        }
        const bool overridden = item->overrides != DrawItem::kNoOverrides;
        // Нужен только альфа-тест: о заменах, которые не подходят, уже
        // сказал MeshPass.
        bindMaterial(
            commands,
            m_context,
            *pipeline->desc().shader,
            material,
            overridden ? &frame.overrides[item->overrides] : nullptr,
            [](std::string_view) {
            }
        );
        const auto index = static_cast<std::size_t>(item - frame.drawItems.data());
        const ObjectUniforms object{
            .model = item->world,
            .normalMatrix = Mat4(glm::transpose(glm::inverse(Mat3(item->world)))),
            .previousModel = index < motion.previousWorlds.size() ? motion.previousWorlds[index] : item->world,
            .receiveShadows = item->receiveShadows ? 1 : 0,
        };
        setUniforms(commands, kObjectBlock, m_context.uniforms.push(object));
        if (skinned && boundSkin != item->skinOffset) {
            setUniforms(commands, kSkinBlock, pushSkinUniforms(m_context.uniforms, frame, *item));
            setUniforms(
                commands,
                kPreviousSkinBlock,
                pushSkinUniforms(m_context.uniforms, motion.previousSkinMatrices, *item)
            );
            boundSkin = item->skinOffset;
        }
        drawMesh(commands, m_context.meshes.get(*item), item->firstIndex, item->indexCount);
    }
}

} // namespace yqlora
