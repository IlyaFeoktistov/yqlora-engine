#include "yqlora/render/GiPass.hpp"

#include "yqlora/math/Half.hpp"
#include "yqlora/render/CubeFaces.hpp"
#include "yqlora/render/DrawBatches.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/GpuZone.hpp"
#include "yqlora/render/MeshLevels.hpp"
#include "yqlora/render/MeshPass.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/TerrainPass.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <string>

namespace yqlora {

namespace {

constexpr std::uint64_t kNever = std::numeric_limits<std::uint64_t>::max();
constexpr rhi::Format kCaptureFormat = rhi::Format::Rgba16Float;
constexpr rhi::BindingSlot kColorSlot{kMaterialSet, 0};
constexpr rhi::BindingSlot kDepthSlot{kMaterialSet, 1};
constexpr rhi::BindingSlot kSkySlot{kMaterialSet, 2};
// Ближняя и дальняя плоскости граней захвата, метры: дальше - небо.
constexpr float kCaptureNear = 0.05f;
constexpr float kCaptureFar = 200.0f;
// Съёмка пробы видит объём и столько метров вокруг него: свет дальше почти
// не долетает, а рисовался бы в каждой грани каждой пробы.
constexpr float kCaptureReach = 30.0f;
// Подмеш, что на грани съёмки меньше стольких пикселей по высоте, не
// рисуется: в свет пробы он почти ничего не даёт.
constexpr float kMinCapturePixels = 2.0f;
// Ландшафт в съёмке - вокруг пробы и грубее: дальности его уровней на эту
// долю (грань в 32 пикселя подробной земли не различает).
constexpr float kCaptureTerrainLodScale = 0.125f;
// Дальше полутора диагоналей ячейки расстояния до стен пробе не нужны.
constexpr float kMaxDistanceCells = 1.5f;

// Повторяет блок GiIntegrate в engine/shaders/post/gi_integrate.frag.
struct alignas(16) GiIntegrateUniforms {
    Mat4 faceViewProjection[kCubeFaceCount]{};
    Mat4 inverseFaceViewProjection[kCubeFaceCount]{};
    Vec3 probe{0.0f};
    float maxDistance = 1.0f;
    IVec2 tileCorner{0};
    int tileSize = 1;
    int distances = 0;
    int faceSize = 1;
    int samples = 1;
};

const UniformLayout kGiIntegrateBlock{
    "GiIntegrate",
    {kMaterialSet, 3},
    sizeof(GiIntegrateUniforms),
    {
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, faceViewProjection),
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, inverseFaceViewProjection),
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, probe),
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, maxDistance),
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, tileCorner),
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, tileSize),
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, distances),
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, faceSize),
        YQLORA_UNIFORM_MEMBER(GiIntegrateUniforms, samples),
    },
};

const UniformLayout* const kIntegrateLayouts[] = {&kGiIntegrateBlock};

int probeCount(const IVec3& counts)
{
    return counts.x * counts.y * counts.z;
}

// Плиток в строке атласа: почти квадратный атлас при любой сетке.
int atlasColumns(const IVec3& counts)
{
    return static_cast<int>(std::ceil(std::sqrt(static_cast<float>(probeCount(counts)))));
}

IVec2 atlasSize(const IVec3& counts, int tile)
{
    const int columns = atlasColumns(counts);
    const int rows = (probeCount(counts) + columns - 1) / columns;

    return {columns * tile, rows * tile};
}

IVec2 tileCorner(int index, const IVec3& counts, int tile)
{
    const int columns = atlasColumns(counts);

    return {index % columns * tile, index / columns * tile};
}

IVec3 probeCoords(int index, const IVec3& counts)
{
    return {index % counts.x, index / counts.x % counts.y, index / (counts.x * counts.y)};
}

std::unique_ptr<rhi::Texture> makeAtlas(rhi::Device& device, IVec2 size, rhi::Format format)
{
    return device.createTexture({
        .width = size.x,
        .height = size.y,
        .format = format,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
}

template <std::size_t Channels>
std::unique_ptr<rhi::Texture> makeTexel(
    rhi::Device& device,
    rhi::Format format,
    const std::array<float, Channels>& value
)
{
    std::array<std::uint16_t, Channels> halves{};
    std::ranges::transform(value, halves.begin(), math::toHalf);

    return device.createTexture({.format = format, .usage = rhi::kSampled}, std::as_bytes(std::span(halves)));
}

std::unique_ptr<rhi::Texture> makeUnitExposure(rhi::Device& device)
{
    constexpr std::array<float, 1> kOne{1.0f};

    return device.createTexture(
        {.format = rhi::Format::R32Float, .usage = rhi::kSampled},
        std::as_bytes(std::span(kOne))
    );
}

} // namespace

GiPass::GiPass(const RenderContext& context, MeshPass& meshes, TerrainPass& terrains)
    : m_context(context)
    , m_meshes(meshes)
    , m_terrains(terrains)
    , m_integrate(context, programs::kGiIntegrate, kIrradianceFormat, kIntegrateLayouts)
    , m_integrateDistances(context, programs::kGiIntegrate, kDistanceFormat, kIntegrateLayouts)
    , m_linear(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_unitExposure(makeUnitExposure(context.device))
    , m_noIrradiance(makeTexel<4>(context.device, kIrradianceFormat, {0.0f, 0.0f, 0.0f, 0.0f}))
    , m_noDistance(makeTexel<2>(context.device, kDistanceFormat, {0.0f, 0.0f}))
{
}

GiPass::~GiPass() = default;

bool GiPass::active(const std::optional<GiVolumeData>& gi)
{
    return gi && gi->intensity > 0.0f;
}

void GiPass::fillUniforms(const std::optional<GiVolumeData>& gi, FrameUniforms& values)
{
    if (!active(gi)) {
        values.giCounts = IVec4(0);
        return;
    }
    values.giOrigin = Vec4(gi->origin, gi->intensity);
    values.giSpacing = Vec4(gi->spacing, 0.0f);
    values.giCounts = IVec4(gi->counts, atlasColumns(gi->counts));
}

GiPass::Textures GiPass::addNone(RenderGraph& graph) const
{
    return {graph.import(*m_noIrradiance), graph.import(*m_noDistance)};
}

GiPass::Volume& GiPass::volumeFor(const GiVolumeData& gi)
{
    Volume& volume = m_volumes[gi.node];
    if (volume.counts != gi.counts) {
        volume.counts = gi.counts;
        volume.irradiance = makeAtlas(m_context.device, atlasSize(gi.counts, kIrradianceTile), kIrradianceFormat);
        volume.distance = makeAtlas(m_context.device, atlasSize(gi.counts, kDistanceTile), kDistanceFormat);
        volume.updated.assign(static_cast<std::size_t>(probeCount(gi.counts)), kNever);
        volume.cleared = false;
    }

    return volume;
}

std::vector<int> GiPass::pickProbes(const GiVolumeData& gi, Volume& volume, const Vec3& camera, float deltaTime) const
{
    // Не снятые - первыми, потом давно не обновлённые, ближние к камере
    // важнее дальних.
    const float spacing = std::max({gi.spacing.x, gi.spacing.y, gi.spacing.z});
    const auto priority = [&](int index) {
        const std::uint64_t updated = volume.updated[static_cast<std::size_t>(index)];
        if (updated == kNever) {
            return std::numeric_limits<float>::max();
        }
        const Vec3 position = gi.origin + Vec3(probeCoords(index, gi.counts)) * gi.spacing;
        const float age = static_cast<float>(m_frame - updated);

        return age / (1.0f + glm::length(position - camera) / spacing);
    };
    std::vector<int> probes(volume.updated.size());
    std::iota(probes.begin(), probes.end(), 0);
    std::size_t count = std::min(static_cast<std::size_t>(gi.probesPerFrame), probes.size());
    // Сняты все: по кругу за refreshSeconds, остаток пробы копится к следующему кадру.
    if (gi.refreshSeconds > 0.0f && std::ranges::find(volume.updated, kNever) == volume.updated.end()) {
        volume.credit += static_cast<float>(probes.size()) * std::max(deltaTime, 0.0f) / gi.refreshSeconds;
        // Не копится сверх кадра: после долгого кадра - не залп снимков.
        volume.credit = std::min(volume.credit, static_cast<float>(gi.probesPerFrame));
        count = std::min(count, static_cast<std::size_t>(volume.credit));
        volume.credit -= static_cast<float>(count);
    }
    std::ranges::partial_sort(probes, probes.begin() + static_cast<std::ptrdiff_t>(count), std::greater<>{}, priority);
    probes.resize(count);

    return probes;
}

GiPass::Textures GiPass::addTo(RenderGraph& graph, const FrameInputs& inputs)
{
    ++m_frame;
    const GiVolumeData& gi = *inputs.frame.gi;
    Volume& volume = volumeFor(gi);
    const Textures atlases{graph.import(*volume.irradiance), graph.import(*volume.distance)};
    if (!volume.cleared) {
        volume.cleared = true;
        for (const RenderGraph::TextureId atlas : {atlases.irradiance, atlases.distance}) {
            graph.addPass({
                .name = "gi clear",
                .color = {atlas, rhi::LoadOp::Clear},
                .clearColor = Vec4(0.0f),
            });
        }
    }

    // Захват светит как кадр, но в нитах (экспозиция 1) и с прошлыми пробами
    // только при многократном отражении.
    EngineTextureIds textures = inputs.textures;
    textures.giIrradiance = atlases.irradiance;
    textures.giDistance = atlases.distance;
    EngineResources resources = inputs.resources;
    textures.exposure.reset();
    resources.giSampler = m_linear.get();
    // Ресурсы грани в записи прохода: текстуры графа и экспозиция 1.
    const rhi::Texture* unitExposure = m_unitExposure.get();
    const auto faceResourcesOf =
        [unitExposure](const EngineResources& base, const RenderGraph& passes, const EngineTextureIds& ids) {
            EngineResources result = withTextures(base, passes, ids);
            result.exposure = unitExposure;

            return result;
        };
    if (!gi.multipleBounces) {
        FrameUniforms single = inputs.frameValues;
        single.giCounts = IVec4(0);
        resources.frame = m_context.uniforms.push(single);
    }

    const RenderGraph::TextureId captureColor = graph.create({
        .width = kFaceSize * kCubeFaceCount,
        .height = kFaceSize,
        .format = kCaptureFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const RenderGraph::TextureId captureDepth = graph.create({
        .width = kFaceSize * kCubeFaceCount,
        .height = kFaceSize,
        .format = kDepthFormat,
        .usage = rhi::kDepthTarget | rhi::kSampled,
    });
    const Vec3 camera = inputs.frame.views.empty() ? gi.origin : inputs.frame.views.front().camera.position;
    const float maxDistance = glm::length(gi.spacing) * kMaxDistanceCells;
    const float reach = glm::length(gi.spacing * Vec3(gi.counts - 1)) + kCaptureReach;
    const Mat4 projection = math::perspective(
        glm::radians(kCubeFaceFovDegrees),
        1.0f,
        kCaptureNear,
        std::min(reach, kCaptureFar)
    );
    for (const int index : pickProbes(gi, volume, camera, inputs.frame.deltaTime)) {
        volume.updated[static_cast<std::size_t>(index)] = m_frame;
        ++m_updates;
        const Vec3 probe = gi.origin + Vec3(probeCoords(index, gi.counts)) * gi.spacing;
        GiIntegrateUniforms integrate{
            .probe = probe,
            .maxDistance = maxDistance,
            .faceSize = kFaceSize,
            .samples = kSamples,
        };
        // Грани рядом в одной цели, одним проходом: у каждой свой вид и свои
        // видимые подмеши. Предпрохода нет - грань мала, и непрозрачное само
        // пишет глубину.
        struct Face {
            rhi::Viewport viewport;
            EngineResources resources;
            // Подмеши грани - копии с самым грубым уровнем детализации: на
            // грани в kFaceSize пикселей подробный не виден.
            std::vector<DrawItem> coarse;
            DrawBatches draws;
            Frustum frustum;
            Vec3 probe{0.0f};
            Mat4 projection{1.0f};
        };
        auto faces = std::make_shared<std::array<Face, kCubeFaceCount>>();
        for (int face = 0; face < kCubeFaceCount; ++face) {
            const Mat4 view = cubeFaceView(probe, face);
            const Mat4 viewProjection = projection * view;
            integrate.faceViewProjection[face] = viewProjection;
            integrate.inverseFaceViewProjection[face] = glm::inverse(viewProjection);
            const ViewData faceView{.camera = {.view = view, .projection = projection, .position = probe}};
            Face& target = (*faces)[static_cast<std::size_t>(face)];
            target.frustum = frustumFromMatrix(viewProjection);
            target.probe = probe;
            target.projection = projection;
            target.viewport = {.x = face * kFaceSize, .y = 0, .width = kFaceSize, .height = kFaceSize};
            target.resources = resources;
            target.resources.view = m_context.uniforms.push(
                ViewUniforms{
                    .viewProjection = viewProjection,
                    .inverseViewProjection = glm::inverse(viewProjection),
                    .unjitteredViewProjection = viewProjection,
                    .previousViewProjection = viewProjection,
                    .cameraPosition = probe,
                }
            );
            PreparedView prepared = prepareView(inputs.frame.drawItems, inputs.frame.materials, faceView);
            prepared.items.resize(prepared.opaqueCount);
            target.coarse.reserve(prepared.items.size());
            for (const DrawItem* item : prepared.items) {
                // Второй уровень полосы растворения - тот же грубый: один раз.
                if (item->lodFade > 0.0f
                    || screenShare(item->bounds, faceView.camera) * static_cast<float>(kFaceSize) < kMinCapturePixels) {
                    continue;
                }
                DrawItem coarse = *item;
                if (coarse.mesh && !coarse.mesh->lods.empty()) {
                    const IndexRange range = levelRange(*coarse.mesh, coarse.mesh->lods.size(), coarse.slot);
                    coarse.firstIndex = range.firstIndex;
                    coarse.indexCount = range.indexCount;
                }
                coarse.lodFade = 0.0f;
                target.coarse.push_back(coarse);
            }
            std::vector<const DrawItem*> items;
            items.reserve(target.coarse.size());
            for (const DrawItem& item : target.coarse) {
                items.push_back(&item);
            }
            target.draws = batchDraws(items, BatchBy::Surface);
        }
        graph.addPass({
            .name = "gi capture",
            .color = {captureColor, rhi::LoadOp::Clear},
            .depth = RenderGraph::Target{captureDepth, rhi::LoadOp::Clear},
            .clearColor = Vec4(0.0f),
            .reads = textures.reads(),
            .record = [this, &frame = inputs.frame, faces, textures, faceResourcesOf](
                          rhi::CommandList& commands,
                          const RenderGraph& passes
                      ) {
                for (const Face& face : *faces) {
                    commands.setViewport(face.viewport);
                    const EngineResources faceResources = faceResourcesOf(face.resources, passes, textures);
                    {
                        const GpuZone zone(commands, m_context.gpuZones, "gi capture meshes");
                        m_meshes.draw(commands, frame, face.draws, faceResources, MeshPass::Depth::Written);
                    }
                    const GpuZone zone(commands, m_context.gpuZones, "gi capture terrain");
                    m_terrains.draw(
                        commands,
                        frame,
                        {
                            .frustum = face.frustum,
                            .lodCamera = face.probe,
                            .lodView = {.projection = face.projection, .screenHeight = static_cast<float>(kFaceSize)},
                            .lodRangeScale = kCaptureTerrainLodScale,
                        },
                        MaterialPass::DepthWritingSurface,
                        kHdrColorFormat,
                        kDepthFormat,
                        faceResources
                    );
                }
            },
        });
        for (const bool distances : {false, true}) {
            const int tile = distances ? kDistanceTile : kIrradianceTile;
            integrate.tileCorner = tileCorner(index, gi.counts, tile);
            integrate.tileSize = tile;
            integrate.distances = distances ? 1 : 0;
            const UniformSlice uniforms = m_context.uniforms.push(integrate);
            const rhi::Viewport viewport{
                .x = integrate.tileCorner.x,
                .y = integrate.tileCorner.y,
                .width = tile,
                .height = tile,
            };
            const RenderGraph::TextureId sky = *textures.environmentSpecular;
            const rhi::Sampler* skySampler = resources.environmentSampler;
            const FullscreenProgram& program = distances ? m_integrateDistances : m_integrate;
            const UniformSlice frameBlock = resources.frame;
            graph.addPass({
                .name = distances ? "gi distances" : "gi irradiance",
                .color = {distances ? atlases.distance : atlases.irradiance, rhi::LoadOp::Load},
                .reads = {captureColor, captureDepth, sky},
                .record = [this, &program, captureColor, captureDepth, sky, skySampler, frameBlock, uniforms, viewport](
                              rhi::CommandList& commands,
                              const RenderGraph& passes
                          ) {
                    commands.setViewport(viewport);
                    commands.bindPipeline(*program.pipeline);
                    bindEngineResources(commands, *program.shader, {.frame = frameBlock});
                    commands.setTexture(kColorSlot.set, kColorSlot.binding, passes.texture(captureColor), *m_nearest);
                    commands.setTexture(kDepthSlot.set, kDepthSlot.binding, passes.texture(captureDepth), *m_nearest);
                    commands.setTexture(kSkySlot.set, kSkySlot.binding, passes.texture(sky), *skySampler);
                    setUniforms(commands, kGiIntegrateBlock, uniforms);
                    commands.draw(kFullscreenTriangleVertices);
                },
            });
        }
    }

    return atlases;
}

} // namespace yqlora
