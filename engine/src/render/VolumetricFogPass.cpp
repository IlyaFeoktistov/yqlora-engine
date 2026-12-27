#include "yqlora/render/VolumetricFogPass.hpp"

#include "yqlora/math/Half.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/HistoryTextures.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace yqlora {

namespace {

constexpr std::string_view kHistoryName = "fog";
constexpr rhi::BindingSlot kVolumeSlot{kMaterialSet, 0};
// Доля прошлого кадра в ячейке, когда он есть: за десяток кадров дрожание
// ячеек сходится к среднему по срезу.
constexpr float kHistoryWeight = 0.9f;
// Без TAA ячейка берётся в середине среза.
constexpr float kSliceMiddle = 0.5f;
// Шаг дрожания по кругу TAA: золотое сечение, точки круга ложатся ровно.
constexpr float kGoldenRatio = 0.618034f;

// Повторяет FogVolume в engine/shaders/post/fog.glsl.
struct alignas(16) FogVolumeUniforms {
    Mat4 worldToLocal{1.0f};
    Mat4 localToWorld{1.0f};
    Vec3 halfSize{0.0f};
    float radius = 0.0f;
    Vec3 albedo{1.0f};
    float density = 0.0f;
    Vec3 noiseOffset{0.0f};
    float noiseScale = 1.0f;
    int type = 0;
    float blendDistance = 0.0f;
    float noiseStrength = 0.0f;
};

FogVolumeUniforms fogVolumeUniforms(const FogVolumeData& volume)
{
    return {
        .worldToLocal = volume.worldToLocal,
        .localToWorld = volume.localToWorld,
        .halfSize = glm::max(volume.shape.size, Vec3(0.0f)) * 0.5f,
        .radius = std::max(volume.shape.radius, 0.0f),
        .albedo = volume.albedo,
        .density = volume.density,
        .noiseOffset = volume.noiseOffset,
        .noiseScale = volume.noiseScale,
        .type = static_cast<int>(volume.shape.type),
        .blendDistance = std::max(volume.shape.blendDistance, 0.0f),
        .noiseStrength = volume.noiseStrength,
    };
}

const std::vector<UniformMember> kFogVolumeMembers{
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, worldToLocal),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, localToWorld),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, halfSize),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, radius),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, albedo),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, density),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, noiseOffset),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, noiseScale),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, type),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, blendDistance),
    YQLORA_UNIFORM_MEMBER(FogVolumeUniforms, noiseStrength),
};

// Повторяет блок Fog в engine/shaders/post/fog.glsl.
struct alignas(16) FogUniforms {
    Mat4 inverseViewProjection{1.0f};
    Mat4 previousViewProjection{1.0f};
    Vec3 cameraForward{0.0f, 0.0f, -1.0f};
    float density = 0.0f;
    Vec3 albedo{1.0f};
    float anisotropy = 0.0f;
    Vec2 gridSize{1.0f};
    float baseHeight = 0.0f;
    float heightFalloff = 0.0f;
    float distance = 1.0f;
    float skyLight = 1.0f;
    float jitter = kSliceMiddle;
    float historyWeight = 0.0f;
    int slices = 1;
    int volumeCount = 0;
    FogVolumeUniforms volumes[kMaxFogVolumes]{};
};

const UniformLayout kFogBlock{
    "Fog",
    {kMaterialSet, 1},
    sizeof(FogUniforms),
    {
        YQLORA_UNIFORM_MEMBER(FogUniforms, inverseViewProjection),
        YQLORA_UNIFORM_MEMBER(FogUniforms, previousViewProjection),
        YQLORA_UNIFORM_MEMBER(FogUniforms, cameraForward),
        YQLORA_UNIFORM_MEMBER(FogUniforms, density),
        YQLORA_UNIFORM_MEMBER(FogUniforms, albedo),
        YQLORA_UNIFORM_MEMBER(FogUniforms, anisotropy),
        YQLORA_UNIFORM_MEMBER(FogUniforms, gridSize),
        YQLORA_UNIFORM_MEMBER(FogUniforms, baseHeight),
        YQLORA_UNIFORM_MEMBER(FogUniforms, heightFalloff),
        YQLORA_UNIFORM_MEMBER(FogUniforms, distance),
        YQLORA_UNIFORM_MEMBER(FogUniforms, skyLight),
        YQLORA_UNIFORM_MEMBER(FogUniforms, jitter),
        YQLORA_UNIFORM_MEMBER(FogUniforms, historyWeight),
        YQLORA_UNIFORM_MEMBER(FogUniforms, slices),
        YQLORA_UNIFORM_MEMBER(FogUniforms, volumeCount),
        YQLORA_UNIFORM_STRUCT_MEMBER(FogUniforms, volumes, kFogVolumeMembers),
    },
};

// Повторяет блок FogSlice в engine/shaders/post/fog.glsl: что меняется от
// прохода к проходу.
struct alignas(16) FogSliceUniforms {
    int slice = 0;
};

const UniformLayout kFogSliceBlock{
    "FogSlice",
    {kMaterialSet, 2},
    sizeof(FogSliceUniforms),
    {
        YQLORA_UNIFORM_MEMBER(FogSliceUniforms, slice),
    },
};

const UniformLayout* const kFogLayouts[] = {&kFogBlock, &kFogSliceBlock};

std::unique_ptr<rhi::Texture> makeNoFog(rhi::Device& device)
{
    const std::array<std::uint16_t, 4>
        pixel{math::toHalf(0.0f), math::toHalf(0.0f), math::toHalf(0.0f), math::toHalf(1.0f)};

    return device.createTexture(
        {.format = VolumetricFogPass::kFogFormat, .usage = rhi::kSampled, .volume = true},
        std::as_bytes(std::span(pixel))
    );
}

} // namespace

VolumetricFogPass::VolumetricFogPass(const RenderContext& context, HistoryTextures& history)
    : m_context(context)
    , m_history(history)
    , m_inject(context, programs::kFogInject, kFogFormat, kFogLayouts)
    , m_integrate(context, programs::kFogIntegrate, kFogFormat, kFogLayouts)
    , m_linear(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_none(makeNoFog(context.device))
{
}

VolumetricFogPass::~VolumetricFogPass() = default;

bool VolumetricFogPass::active(const VolumetricFog& settings, std::size_t volumes)
{
    return settings.enabled && (settings.density > 0.0f || volumes > 0);
}

int VolumetricFogPass::slicesOf(const VolumetricFog& settings, std::size_t volumes)
{
    return active(settings, volumes) ? std::clamp(settings.slices, kMinFogSlices, kMaxFogSlices) : 0;
}

RenderGraph::TextureId VolumetricFogPass::addNone(RenderGraph& graph) const
{
    return graph.import(*m_none);
}

RenderGraph::TextureId VolumetricFogPass::addTo(
    RenderGraph& graph,
    const ViewInputs& inputs,
    std::span<const FogVolumeData> volumes
) const
{
    const VolumetricFog& settings = inputs.view.postProcess.volumetricFog;
    const int slices = slicesOf(settings, volumes.size());
    const rhi::TextureDesc grid{
        .width = std::max(1, (inputs.frameSize.x + kCellPixels - 1) / kCellPixels),
        .height = std::max(1, (inputs.frameSize.y + kCellPixels - 1) / kCellPixels),
        .format = kFogFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
        .volume = true,
        .depth = slices,
    };
    const HistoryTextures::Acquired history = m_history.acquire(
        {inputs.target, inputs.view.cameraNode, kHistoryName},
        grid
    );
    const RenderGraph::TextureId previous = graph.import(history.previous);
    const RenderGraph::TextureId cells = graph.import(history.current);
    const RenderGraph::TextureId integrated = graph.create(grid);

    const CameraData& camera = inputs.view.camera;
    const bool withHistory = inputs.temporal && !history.fresh && !inputs.motion.fresh;
    FogUniforms base{
        .inverseViewProjection = glm::inverse(camera.projection * camera.view),
        .previousViewProjection = inputs.motion.previousViewProjection,
        .cameraForward = -Vec3(glm::inverse(camera.view)[2]),
        .density = std::clamp(settings.density, 0.0f, kMaxFogDensity),
        .albedo = math::srgbToLinear(glm::clamp(settings.albedo, Vec3(0.0f), Vec3(1.0f))),
        .anisotropy = std::clamp(settings.anisotropy, -kMaxFogAnisotropy, kMaxFogAnisotropy),
        .gridSize = Vec2(static_cast<float>(grid.width), static_cast<float>(grid.height)),
        .baseHeight = settings.baseHeight,
        .heightFalloff = std::max(settings.heightFalloff, 0.0f),
        .distance = std::clamp(settings.distance, kMinFogDistance, kMaxFogDistance),
        .skyLight = std::clamp(settings.skyLight, 0.0f, 1.0f),
        .jitter = inputs.temporal
                      ? std::fmod(kSliceMiddle + static_cast<float>(inputs.motion.phase) * kGoldenRatio, 1.0f)
                      : kSliceMiddle,
        .historyWeight = withHistory ? kHistoryWeight : 0.0f,
        .slices = slices,
    };
    const std::size_t count = std::min(volumes.size(), kMaxFogVolumes);
    base.volumeCount = static_cast<int>(count);
    for (std::size_t i = 0; i < count; ++i) {
        base.volumes[i] = fogVolumeUniforms(volumes[i]);
    }

    const UniformSlice uniforms = m_context.uniforms.push(base);
    std::vector<RenderGraph::TextureId> injectReads = inputs.textures.reads();
    injectReads.push_back(previous);
    for (int slice = 0; slice < slices; ++slice) {
        const UniformSlice sliceUniforms = m_context.uniforms.push(FogSliceUniforms{.slice = slice});
        graph.addPass({
            .name = "fog inject " + std::to_string(slice),
            .color = {cells, rhi::LoadOp::Load, slice},
            .reads = injectReads,
            .record =
                [this, previous, uniforms, sliceUniforms, resources = inputs.resources, textures = inputs.textures](
                    rhi::CommandList& commands,
                    const RenderGraph& passes
                ) {
                    commands.bindPipeline(*m_inject.pipeline);
                    bindEngineResources(commands, *m_inject.shader, withTextures(resources, passes, textures));
                    commands.setTexture(kVolumeSlot.set, kVolumeSlot.binding, passes.texture(previous), *m_linear);
                    setUniforms(commands, kFogBlock, uniforms);
                    setUniforms(commands, kFogSliceBlock, sliceUniforms);
                    commands.draw(kFullscreenTriangleVertices);
                },
        });
    }
    for (int slice = 0; slice < slices; ++slice) {
        const UniformSlice sliceUniforms = m_context.uniforms.push(FogSliceUniforms{.slice = slice});
        graph.addPass({
            .name = "fog integrate " + std::to_string(slice),
            .color = {integrated, rhi::LoadOp::Load, slice},
            .reads = {cells},
            .record = [this, cells, uniforms, sliceUniforms, view = inputs.resources.view](
                          rhi::CommandList& commands,
                          const RenderGraph& passes
                      ) {
                commands.bindPipeline(*m_integrate.pipeline);
                bindEngineResources(commands, *m_integrate.shader, {.view = view});
                commands.setTexture(kVolumeSlot.set, kVolumeSlot.binding, passes.texture(cells), *m_nearest);
                setUniforms(commands, kFogBlock, uniforms);
                setUniforms(commands, kFogSliceBlock, sliceUniforms);
                commands.draw(kFullscreenTriangleVertices);
            },
        });
    }

    return integrated;
}

} // namespace yqlora
