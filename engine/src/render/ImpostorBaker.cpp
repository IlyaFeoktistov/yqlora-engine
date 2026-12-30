#include "yqlora/render/ImpostorBaker.hpp"

#include "yqlora/render/EngineBindings.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/ViewPass.hpp"

#include <algorithm>
#include <cstring>
#include <memory>

namespace yqlora {

namespace {

constexpr std::array<ImpostorChannel, kImpostorChannels> kChannels{
    ImpostorChannel::Color,
    ImpostorChannel::NormalDepth,
    ImpostorChannel::Surface,
    ImpostorChannel::Emission,
};
// Байт на пиксель цели свечения (половинные float).
constexpr std::size_t kRgba16FloatBytes = 8;
// Меньше такого радиуса меш - точка: сферу кадра всё равно нужно задать.
constexpr float kMinRadius = 1e-4f;

bool validSettings(const ImpostorSettings& settings)
{
    return settings.frames >= kMinImpostorFrames && settings.frames <= kMaxImpostorFrames
           && settings.frameSize >= kMinImpostorFrameSize && settings.frameSize <= kMaxImpostorFrameSize;
}

// Пиксели цели (readPixels: сверху вниз, как видно) в TextureData атласа
// канала: строки - в координатах текстуры, строка 0 - v = 0, как окно
// просмотра кадров (rhi::Viewport).
TextureData atlasOf(ImpostorChannel channel, int side, const std::vector<std::byte>& pixels)
{
    TextureData atlas{
        .width = side,
        .height = side,
        .format = channel == ImpostorChannel::Emission ? PixelFormat::Rgba16Float : PixelFormat::Rgba8,
    };
    atlas.sampling.colorSpace = channel == ImpostorChannel::Color ? ColorSpace::Srgb : ColorSpace::Linear;
    atlas.sampling.wrap = TextureWrap::Clamp;
    atlas.pixels.resize(pixels.size());
    const std::size_t row = pixels.size() / static_cast<std::size_t>(side);
    for (std::size_t y = 0; y < static_cast<std::size_t>(side); ++y) {
        std::memcpy(atlas.pixels.data() + y * row, pixels.data() + (static_cast<std::size_t>(side) - 1 - y) * row, row);
    }

    return atlas;
}

// Есть ли в атласе свечения хоть что-то кроме нуля (у половинного float
// ноль - нулевые байты; альфа покрытия не в счёт).
bool anyEmission(const TextureData& atlas)
{
    for (std::size_t pixel = 0; pixel + kRgba16FloatBytes <= atlas.pixels.size(); pixel += kRgba16FloatBytes) {
        // Три канала цвета по два байта, без альфы.
        constexpr std::size_t kColorBytes = 6;
        if (std::any_of(
                atlas.pixels.begin() + static_cast<std::ptrdiff_t>(pixel),
                atlas.pixels.begin() + static_cast<std::ptrdiff_t>(pixel + kColorBytes),
                [](std::uint8_t byte) {
                    return byte != 0;
                }
            )) {
            return true;
        }
    }

    return false;
}

} // namespace

rhi::Format impostorChannelFormat(ImpostorChannel channel)
{
    switch (channel) {
    case ImpostorChannel::Color: return rhi::Format::Rgba8Srgb;
    case ImpostorChannel::NormalDepth:
    case ImpostorChannel::Surface: return rhi::Format::Rgba8;
    case ImpostorChannel::Emission: return rhi::Format::Rgba16Float;
    }

    return rhi::Format::Rgba8;
}

ImpostorBaker::ImpostorBaker(const RenderContext& context)
    : m_context(context)
{
}

std::optional<ImpostorBake> ImpostorBaker::bake(const ImpostorBakeRequest& request, ResourceCache& resources)
{
    if (!request.mesh || request.mesh->submeshes.empty() || !validSettings(request.settings)) {
        return std::nullopt;
    }
    const MeshData& mesh = *request.mesh;
    const ImpostorSettings& settings = request.settings;

    // Подмеши подробнейшего уровня в осях меша, материалами слотов.
    FrameData frame;
    FrameMaterials materials(resources, frame);
    std::vector<DrawItem> items;
    for (std::size_t slot = 0; slot < mesh.submeshes.size(); ++slot) {
        const ResourceId material = slot < request.materials.size() ? request.materials[slot] : 0;
        const std::size_t index = materials.surface(material);
        if (blendsOver(frame.materials[index].data->blend)) {
            continue;
        }
        const IndexRange range = levelRange(mesh, 0, slot);
        if (range.indexCount == 0) {
            continue;
        }
        items.push_back({
            .mesh = &mesh,
            .meshId = request.meshId,
            .meshRevision = request.meshRevision,
            .firstIndex = range.firstIndex,
            .indexCount = range.indexCount,
            .bounds = mesh.bounds,
            .material = index,
            .slot = static_cast<std::uint32_t>(slot),
        });
    }
    if (items.empty()) {
        return std::nullopt;
    }

    ImpostorBake result;
    result.data = {
        .frames = settings.frames,
        .frameSize = settings.frameSize,
        .hemisphere = settings.hemisphere,
        .center = (mesh.bounds.min + mesh.bounds.max) * 0.5f,
        .radius = std::max(glm::length(mesh.bounds.max - mesh.bounds.min) * 0.5f, kMinRadius),
        .screenSize = settings.screenSize,
    };
    const ImpostorData& data = result.data;
    const int side = settings.frames * settings.frameSize;
    const Mat4 projection = impostorFrameProjection(data.radius);

    rhi::Device& device = m_context.device;
    std::array<std::unique_ptr<rhi::Texture>, kImpostorChannels> targets;
    for (const ImpostorChannel channel : kChannels) {
        targets[static_cast<std::size_t>(channel)] = device.createTexture({
            .width = side,
            .height = side,
            .format = impostorChannelFormat(channel),
            .usage = rhi::kColorTarget | rhi::kSampled,
        });
    }
    const std::unique_ptr<rhi::Texture> depth = device.createTexture({
        .width = side,
        .height = side,
        .format = kDepthFormat,
        .usage = rhi::kDepthTarget,
    });

    // Вид и кадр запекания на каждый кадр атласа: блоки - в кольце, до прохода.
    struct FrameView {
        rhi::Viewport viewport;
        UniformSlice view;
        Vec3 direction;
    };
    std::vector<FrameView> views;
    for (int y = 0; y < settings.frames; ++y) {
        for (int x = 0; x < settings.frames; ++x) {
            const Vec3 direction = impostorFrameDirection(x, y, settings.frames, settings.hemisphere);
            const Mat4 viewProjection = projection * impostorFrameView(data.center, data.radius, direction);
            views.push_back({
                .viewport =
                    {.x = x * settings.frameSize,
                     .y = y * settings.frameSize,
                     .width = settings.frameSize,
                     .height = settings.frameSize},
                .view = m_context.uniforms.push(
                    ViewUniforms{
                        .viewProjection = viewProjection,
                        .inverseViewProjection = glm::inverse(viewProjection),
                        .unjitteredViewProjection = viewProjection,
                        .previousViewProjection = viewProjection,
                        .cameraPosition = impostorFrameEye(data.center, data.radius, direction),
                    }
                ),
                .direction = direction,
            });
        }
    }
    const UniformSlice frameBlock = m_context.uniforms.push(frameUniforms(frame));
    const UniformSlice object = m_context.uniforms.push(ObjectUniforms{});

    TransientTextures transients(device);
    RenderGraph graph(transients);
    const RenderGraph::TextureId depthId = graph.import(*depth);
    for (const ImpostorChannel channel : kChannels) {
        const rhi::Format format = impostorChannelFormat(channel);
        std::vector<UniformSlice> bakes;
        for (const FrameView& view : views) {
            bakes.push_back(m_context.uniforms.push(
                ImpostorBakeUniforms{
                    .centerRadius = Vec4(data.center, data.radius),
                    .direction = Vec4(view.direction, 0.0f),
                    .channel = static_cast<int>(channel),
                }
            ));
        }
        graph.addPass({
            .name = "impostor bake",
            .color = {graph.import(*targets[static_cast<std::size_t>(channel)]), rhi::LoadOp::Clear},
            .depth = RenderGraph::Target{depthId, rhi::LoadOp::Clear},
            .clearColor = Vec4(0.0f),
            .record = [&, format, bakes = std::move(bakes)](rhi::CommandList& commands, const RenderGraph&) {
                for (std::size_t v = 0; v < views.size(); ++v) {
                    commands.setViewport(views[v].viewport);
                    for (const DrawItem& item : items) {
                        const FrameMaterial& material = frame.materials[item.material];
                        const rhi::Pipeline* pipeline = m_context.pipelines.get(
                            material,
                            MaterialPass::ImpostorCapture,
                            format,
                            kDepthFormat
                        );
                        if (!pipeline) {
                            continue;
                        }
                        commands.bindPipeline(*pipeline);
                        const rhi::Shader& shader = *pipeline->desc().shader;
                        bindEngineResources(commands, shader, {.frame = frameBlock, .view = views[v].view});
                        if (shader.findBinding(kImpostorBakeBlock.slot)) {
                            setUniforms(commands, kImpostorBakeBlock, bakes[v]);
                        }
                        const FrameOverrides* overrides = nullptr;
                        bindMaterial(commands, m_context, shader, material, overrides, [](std::string_view) {
                        });
                        setUniforms(commands, kObjectBlock, object);
                        drawItem(commands, m_context.meshes, item);
                    }
                }
            },
        });
    }
    graph.execute(device.commands());

    for (const ImpostorChannel channel : kChannels) {
        const std::size_t index = static_cast<std::size_t>(channel);
        result.atlases[index] = atlasOf(channel, side, device.readPixels(*targets[index]));
    }
    const std::size_t emission = static_cast<std::size_t>(ImpostorChannel::Emission);
    if (!anyEmission(result.atlases[emission])) {
        result.atlases[emission] = {};
    }

    return result;
}

} // namespace yqlora
