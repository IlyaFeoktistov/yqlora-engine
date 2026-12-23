#include "yqlora/render/UiPass.hpp"

#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/GpuTexture.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaders.hpp"
#include "yqlora/shader/ShaderBuild.hpp"
#include "yqlora/shader/ShaderProfile.hpp"
#include "yqlora/text/GlyphAtlas.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace yqlora {

namespace {

// Блок Ui в engine/shaders/ui/ui.vert и ui.frag.
struct alignas(16) UiUniforms {
    Vec2 screenSize{0.0f};
    float encodeTexture = 0.0f;
    // Больше нуля - пакет глифов: ширина поля расстояний в пикселях атласа.
    float distanceRange = 0.0f;
};

const UniformLayout kUiBlock{
    "Ui",
    {kMaterialSet, 0},
    sizeof(UiUniforms),
    {
        YQLORA_UNIFORM_MEMBER(UiUniforms, screenSize),
        YQLORA_UNIFORM_MEMBER(UiUniforms, encodeTexture),
        YQLORA_UNIFORM_MEMBER(UiUniforms, distanceRange),
    },
};

const UniformLayout* const kUiLayouts[] = {&kUiBlock};

constexpr rhi::BindingSlot kUiTextureSlot{kMaterialSet, 1};

static_assert(offsetof(UiVertex, uv) == offsetof(UiVertex, position) + sizeof(Vec2), "position and uv are one input");

rhi::VertexLayout uiVertexLayout()
{
    return {
        .stride = sizeof(UiVertex),
        .attributes = {
            // Положение и uv подряд одним входом: входов у шейдера не больше четырёх.
            {0, rhi::VertexFormat::Float4, offsetof(UiVertex, position)},
            {1, rhi::VertexFormat::Float4, offsetof(UiVertex, color)},
            {2, rhi::VertexFormat::Float4, offsetof(UiVertex, box)},
            {3, rhi::VertexFormat::Float4, offsetof(UiVertex, borderColor)},
        },
    };
}

// Обрезка из пикселей экрана интерфейса в пиксели цели размера target, в её пределах.
rhi::ScissorRect scissorOf(const Rect& clip, const Vec2& screen, const Vec2& target)
{
    const Vec2 scale = target / screen;
    const Vec2 min = glm::clamp(glm::round(clip.min() * scale), Vec2(0.0f), target);
    const Vec2 max = glm::clamp(glm::round(clip.max() * scale), min, target);

    return {
        .x = static_cast<int>(min.x),
        .y = static_cast<int>(min.y),
        .width = static_cast<int>(max.x - min.x),
        .height = static_cast<int>(max.y - min.y),
    };
}

} // namespace

UiPass::UiPass(const RenderContext& context)
    : m_context(context)
{
    m_shader = context.device.createShader(buildBuiltinShader(
        context.shaders,
        {
            .name = "ui",
            .vertexPath = engineShaderPath("ui/ui.vert"),
            .fragmentPath = engineShaderPath("ui/ui.frag"),
            .layouts = kUiLayouts,
        }
    ));
    m_pipeline = context.device.createPipeline({
        .shader = m_shader.get(),
        .vertexLayout = uiVertexLayout(),
        .depthTest = false,
        .depthWrite = false,
        .cull = rhi::CullMode::None,
        .blend = rhi::BlendMode::Alpha,
        .colorFormat = kOutputColorFormat,
        .depthFormat = rhi::Format::None,
    });
}

UiPass::~UiPass() = default;

void UiPass::addTo(RenderGraph& graph, const FrameData& frame, RenderGraph::TextureId target) const
{
    const UiFrameData& ui = frame.ui;
    if (ui.empty() || ui.screenSize.x <= 0.0f || ui.screenSize.y <= 0.0f) {
        return;
    }
    const BufferSlice vertices = m_context.vertices.push(std::as_bytes(std::span(ui.vertices)));
    graph.addPass({
        .name = "ui",
        .color = {target, rhi::LoadOp::Load},
        .record = [this, &ui, vertices, target](rhi::CommandList& commands, const RenderGraph& passes) {
            const rhi::TextureDesc& desc = passes.texture(target).desc();
            const Vec2 targetSize(static_cast<float>(desc.width), static_cast<float>(desc.height));
            const rhi::ScissorRect whole{.width = desc.width, .height = desc.height};
            commands.bindPipeline(*m_pipeline);
            commands.setVertexBuffer(*vertices.buffer, vertices.offset);
            for (const UiBatchData& batch : ui.batches) {
                const bool srgb = batch.texture.data && gpuTextureFormat(*batch.texture.data) == rhi::Format::Rgba8Srgb;
                const UniformSlice uniforms = m_context.uniforms.push(
                    UiUniforms{
                        .screenSize = ui.screenSize,
                        .encodeTexture = srgb ? 1.0f : 0.0f,
                        .distanceRange = batch.distanceField ? GlyphAtlas::kDistanceRange : 0.0f,
                    }
                );
                setUniforms(commands, kUiBlock, uniforms);
                commands.setTexture(
                    kUiTextureSlot.set,
                    kUiTextureSlot.binding,
                    m_context.textures.texture(batch.texture),
                    m_context.textures.sampler(batch.texture)
                );
                commands.setScissor(batch.clip ? scissorOf(*batch.clip, ui.screenSize, targetSize) : whole);
                commands.draw(batch.vertexCount, batch.firstVertex);
            }
        },
    });
}

} // namespace yqlora
