#include "yqlora/render/SceneRenderer.hpp"

#include "yqlora/render/AmbientOcclusionPass.hpp"
#include "yqlora/render/AtmospherePass.hpp"
#include "yqlora/render/BloomPass.hpp"
#include "yqlora/render/CloudsPass.hpp"
#include "yqlora/render/ColorGrading.hpp"
#include "yqlora/render/DebugLinePass.hpp"
#include "yqlora/render/DecalAtlas.hpp"
#include "yqlora/render/DecalTable.hpp"
#include "yqlora/render/DepthPrepass.hpp"
#include "yqlora/render/DofPass.hpp"
#include "yqlora/render/DownsamplePass.hpp"
#include "yqlora/render/DrawBatches.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/EnvironmentLighting.hpp"
#include "yqlora/render/ExposurePass.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/GiPass.hpp"
#include "yqlora/render/LensPass.hpp"
#include "yqlora/render/LookPass.hpp"
#include "yqlora/render/MeshPass.hpp"
#include "yqlora/render/MotionBlurPass.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/OutlineEffectPass.hpp"
#include "yqlora/render/OutputPass.hpp"
#include "yqlora/render/ParticlePass.hpp"
#include "yqlora/render/PostEffectPass.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/ScreenGiPass.hpp"
#include "yqlora/render/ShadowPass.hpp"
#include "yqlora/render/SkyPass.hpp"
#include "yqlora/render/TaaPass.hpp"
#include "yqlora/render/TerrainPass.hpp"
#include "yqlora/render/UiPass.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/UpscalePass.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/render/VolumetricFogPass.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <vector>

namespace yqlora {

namespace {

// Кадр без единого вида (в сцене нет активной камеры).
const Vec4 kNoViewColor(0.0f, 0.0f, 0.0f, 1.0f);

// Ландшафты вида: уровни по его камере и высоте цели в пикселях, отсечение
// - его пирамидой и маской.
TerrainPass::View terrainView(const ViewData& view, int screenHeight)
{
    return {
        .frustum = frustumFromMatrix(view.camera.projection * view.camera.view),
        .lodCamera = view.camera.position,
        .lodView = {.projection = view.camera.projection, .screenHeight = static_cast<float>(screenHeight)},
        .mask = view.mask,
    };
}

// Sky стирает цвет в чёрный: небо закрасит то, что останется пустым.
rhi::LoadOp colorLoad(CameraClear clear)
{
    return clear == CameraClear::ColorAndDepth || clear == CameraClear::Sky ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
}

const Vec4 kSkyClearColor(0.0f, 0.0f, 0.0f, 1.0f);

rhi::LoadOp depthLoad(CameraClear clear)
{
    return clear == CameraClear::Nothing ? rhi::LoadOp::Load : rhi::LoadOp::Clear;
}

// Поворот лучей бликов: вместе с камерой, по её курсу и наклону.
float starburstAngle(const ViewData& view)
{
    const Vec3 forward = -Vec3(glm::inverse(view.camera.view)[2]);

    return std::atan2(forward.x, -forward.z) + forward.y;
}

// Сторона цели сцены при масштабе рендера scale.
int scaledSide(int side, float scale)
{
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(side) * scale)));
}

} // namespace

SceneRenderer::SceneRenderer(
    const RenderContext& context,
    TransientTextures& transients,
    HistoryTextures& history,
    MotionHistory& motion
)
    : m_context(context)
    , m_transients(transients)
    , m_motion(motion)
    , m_terrain(std::make_unique<TerrainPass>(context))
    , m_atmosphere(std::make_unique<AtmospherePass>(context))
    , m_debugLines(std::make_unique<DebugLinePass>(context))
    , m_environment(std::make_unique<EnvironmentLighting>(context))
    , m_downsample(std::make_unique<DownsamplePass>(context))
    , m_exposure(std::make_unique<ExposurePass>(context, history, *m_downsample))
    , m_bloom(std::make_unique<BloomPass>(context, *m_downsample))
    , m_prepass(std::make_unique<DepthPrepass>(context))
    , m_ambientOcclusion(std::make_unique<AmbientOcclusionPass>(context))
    , m_fog(std::make_unique<VolumetricFogPass>(context, history))
    , m_clouds(std::make_unique<CloudsPass>(context, history))
    , m_taa(std::make_unique<TaaPass>(context, history))
    , m_fxaa(std::make_unique<FxaaPass>(context))
    , m_dof(std::make_unique<DofPass>(context))
    , m_motionBlur(std::make_unique<MotionBlurPass>(context))
    , m_look(std::make_unique<LookPass>(context))
    , m_outline(std::make_unique<OutlineEffectPass>(context))
    , m_lens(std::make_unique<LensPass>(context, *m_downsample))
    , m_gradingLut(std::make_unique<GradingLutTexture>(context.device))
    , m_postEffects(std::make_unique<PostEffectPass>(context))
    , m_meshPass(std::make_unique<MeshPass>(context))
    , m_particlePass(std::make_unique<ParticlePass>(context))
    , m_outputPass(std::make_unique<OutputPass>(context))
    , m_shadowPass(std::make_unique<ShadowPass>(context, *m_terrain))
    , m_uiPass(std::make_unique<UiPass>(context))
    , m_upscalePass(std::make_unique<UpscalePass>(context))
    , m_gi(std::make_unique<GiPass>(context, *m_meshPass, *m_terrain))
    , m_screenGi(std::make_unique<ScreenGiPass>(context, history))
    , m_decals(std::make_unique<DecalAtlas>(context))
    , m_decalTable(std::make_unique<DecalTable>(context))
{
}

SceneRenderer::~SceneRenderer() = default;

void SceneRenderer::endFrame()
{
    m_terrain->endFrame();
}

void SceneRenderer::draw(
    const FrameData& frame,
    rhi::Texture& color,
    rhi::Texture& depth,
    std::optional<rhi::ResourceState> finalColorState
)
{
    RenderGraph graph(m_transients);
    const RenderGraph::TextureId colorId = graph.import(color, finalColorState);
    const RenderGraph::TextureId depthId = graph.import(depth);
    if (frame.views.empty()) {
        graph.addPass({
            .name = "no camera",
            .color = {colorId, rhi::LoadOp::Clear},
            .depth = RenderGraph::Target{depthId, rhi::LoadOp::Clear},
            .clearColor = kNoViewColor,
        });
        m_uiPass->addTo(graph, frame, colorId);
        graph.execute(m_context.device.commands(), m_context.gpuZones);

        return;
    }

    // Свет и смешивание прозрачного считаются в линейном RGB, поэтому сцена
    // идёт в HDR-цель со своей глубиной, которую читают проходы после
    // сцены (глубину заднего буфера окна прочитать нельзя). При масштабе
    // рендера меньше 1 цели сцены меньше, а до итоговой кадр растягивает
    // UpscalePass; проходы владельца вида рисуют в итоговую цель с глубиной
    // сцены, и такой кадр рисуется в полном размере.
    const bool ownerPasses = std::ranges::any_of(frame.views, [](const ViewData& view) {
        return !view.passes.empty();
    });
    const bool scaled = frame.renderScale < 1.0f && !ownerPasses;
    const int width = scaled ? scaledSide(color.desc().width, frame.renderScale) : color.desc().width;
    const int height = scaled ? scaledSide(color.desc().height, frame.renderScale) : color.desc().height;
    // Ошибку формы ландшафта видно в пикселях итоговой цели, даже если сцена
    // рисуется меньше и растягивается до неё.
    const int screenHeight = color.desc().height;
    const RenderGraph::TextureId hdrId = graph.create({
        .width = width,
        .height = height,
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const RenderGraph::TextureId sceneDepthId = graph.create({
        .width = width,
        .height = height,
        .format = kDepthFormat,
        .usage = rhi::kDepthTarget | rhi::kSampled,
    });
    const AtmosphereUniforms atmosphere = atmosphereUniforms(frame.environment.atmosphere);
    FrameUniforms uniforms = frameUniforms(frame);
    uniforms.environmentMaxMip = EnvironmentLighting::kMaxSpecularMip;
    uniforms.cloudShadow = CloudsPass::shadowArea(frame);
    GiPass::fillUniforms(frame.gi, uniforms);
    const DecalAtlas::Frame decals = m_decals->addTo(graph, frame);
    const DecalTable::Frame decalTable = m_decalTable->addTo(graph, frame, *m_decals);
    const TerrainLayerAtlas::Frame terrainLayers = m_terrain->addTo(graph, frame);
    const EngineResources frameResources{
        .frame = m_context.uniforms.push(uniforms),
        .atmosphere = m_context.uniforms.push(atmosphere),
        .lutSampler = &m_atmosphere->lutSampler(),
        .environmentSampler = &m_environment->sampler(),
        .shadowCompareSampler = &m_shadowPass->compareSampler(),
        .shadowDepthSampler = &m_shadowPass->depthSampler(),
        .exposureSampler = &m_exposure->sampler(),
        .ambientOcclusionSampler = &m_ambientOcclusion->sampler(),
        .volumetricFogSampler = &m_fog->sampler(),
        .cloudNoiseSampler = &m_clouds->noiseSampler(),
        .cloudsSampler = &m_clouds->cloudsSampler(),
        .giSampler = &m_gi->sampler(),
        .screenGiSampler = &m_screenGi->sampler(),
        .decalTableSampler = &m_decalTable->sampler(),
        .decalSampler = &m_decals->sampler(),
        .terrainSampler = &m_terrain->layerSampler(),
    };
    const AtmospherePass::FrameLuts frameLuts = m_atmosphere->addFrame(graph, atmosphere, frameResources);

    const RenderGraph::TextureId shadowAtlas = m_shadowPass->addAtlas(graph, frame, screenHeight);

    // Ресурсы каждого вида: его блок View, таблицы атмосферы и тени.
    std::vector<PreparedView> prepared(frame.views.size());
    // Вызовы непрозрачного каждого вида - общие у предпрохода и основного
    // прохода.
    std::vector<DrawBatches> opaqueDraws(frame.views.size());
    std::vector<PreparedParticles> preparedParticles(frame.views.size());
    std::vector<UniformSlice> viewUniforms(frame.views.size());
    std::vector<EngineResources> viewResources(frame.views.size(), frameResources);
    std::vector<EngineTextureIds> viewTextures(frame.views.size());
    std::vector<ExposurePass::ViewExposureIds> exposures(frame.views.size());
    // Сглаживание всего кадра - главной камеры: виды рисуются в одну HDR-цель.
    const PostProcessEffects& effects = frame.views.front().postProcess;
    const bool taa = effects.antialiasing.mode == AntialiasingMode::Taa;
    std::vector<ViewMotion> motions(frame.views.size());
    // Проходам владельцев видов - без дрожания: они рисуют поверх готового кадра.
    std::vector<UniformSlice> ownerUniforms(frame.views.size());
    for (std::size_t i = 0; i < frame.views.size(); ++i) {
        const ViewData& view = frame.views[i];
        prepared[i] = prepareView(frame.drawItems, frame.materials, view);
        m_context.objectsDrawn += static_cast<std::uint32_t>(prepared[i].items.size());
        m_context.objectsCulled += static_cast<std::uint32_t>(prepared[i].culled);
        preparedParticles[i] = prepareParticles(frame.particles, frame.materials, view);
        motions[i] = m_motion.advance(frame, view, &color, IVec2(width, height), taa);
        const Mat4 viewProjection = view.camera.projection * view.camera.view;
        // Дрожание - сдвиг в NDC после проекции: x + jitter * w.
        const Mat4 jittered = glm::translate(Mat4(1.0f), Vec3(motions[i].jitter, 0.0f)) * viewProjection;
        const ViewUniforms values{
            .viewProjection = jittered,
            .inverseViewProjection = glm::inverse(jittered),
            .unjitteredViewProjection = viewProjection,
            .previousViewProjection = motions[i].previousViewProjection,
            .cameraPosition = view.camera.position,
            .fogDistance = std::clamp(view.postProcess.volumetricFog.distance, kMinFogDistance, kMaxFogDistance),
            .fogSlices = VolumetricFogPass::slicesOf(view.postProcess.volumetricFog, frame.fogVolumes.size()),
            .frame = static_cast<int>(motions[i].frame),
            .noisePhase = taa ? static_cast<int>(motions[i].phase) : 0,
        };
        viewUniforms[i] = m_context.uniforms.push(values);
        ViewUniforms owner = values;
        owner.viewProjection = viewProjection;
        owner.inverseViewProjection = glm::inverse(viewProjection);
        ownerUniforms[i] = m_context.uniforms.push(owner);
        viewResources[i].view = viewUniforms[i];
        const AtmospherePass::ViewLuts luts = m_atmosphere->addView(graph, atmosphere, viewResources[i], frameLuts);
        std::vector<ShadowCascade> cascades;
        const RenderGraph::TextureId shadowCascades = m_shadowPass
                                                          ->addCascades(graph, frame, view, screenHeight, cascades);
        viewResources[i].shadows = m_context.uniforms.push(shadowUniforms(frame, view, cascades));
        exposures[i] = m_exposure->addTo(graph, view, &color);
        viewTextures[i] = {
            .transmittance = frameLuts.transmittance,
            .skyView = luts.skyView,
            .aerialPerspective = luts.aerialPerspective,
            .shadowCascades = shadowCascades,
            .shadowAtlas = shadowAtlas,
            .exposure = exposures[i].drawn,
            .decalTable = decalTable.table,
            .decalGrid = decalTable.grid,
            .decalColor = decals.color,
            .decalSurface = decals.surface,
            .decalEmission = decals.emission,
            .terrainAlbedo = terrainLayers.albedo,
            .terrainNormal = terrainLayers.normal,
            .terrainMask = terrainLayers.mask,
        };
    }
    // Шум облаков нужен и небу видов, и захвату неба в освещение.
    if (CloudsPass::needsNoise(frame)) {
        const CloudsPass::Noise noise = m_clouds->addNoise(graph);
        for (EngineTextureIds& textures : viewTextures) {
            textures.cloudShape = noise.shape;
            textures.cloudDetail = noise.detail;
        }
    }
    // Небо для освещения - из камеры первого вида, обычно главной.
    const EnvironmentLighting::Textures
        environment = m_environment->addTo(graph, frame, viewResources.front(), viewTextures.front());

    const DebugLinePass::Lines debugLines = m_debugLines->upload(frame);
    // Векторы движения нужны TAA и размытию в движении; где ничего не
    // нарисовано, остаётся kNoVelocity.
    const bool motionBlur = effects.motionBlur.enabled && effects.motionBlur.shutterAngle > 0.0f;
    const std::optional<RenderGraph::TextureId> velocityId = taa || motionBlur
                                                                 ? std::optional(graph.create({
                                                                       .width = width,
                                                                       .height = height,
                                                                       .format = DepthPrepass::kVelocityFormat,
                                                                       .usage = rhi::kColorTarget | rhi::kSampled,
                                                                   }))
                                                                 : std::nullopt;
    const bool clouds = CloudsPass::active(frame);
    const RenderGraph::TextureId
        cloudShadow = clouds ? m_clouds->addShadow(graph, frame, viewResources.front(), viewTextures.front())
                             : m_clouds->addNoShadow(graph);
    // Пробы GI - до видов: виды берут уже обновлённые.
    GiPass::Textures gi;
    if (GiPass::active(frame.gi)) {
        EngineTextureIds capture = viewTextures.front();
        capture.ambientHarmonics = environment.harmonics;
        capture.environmentSpecular = environment.specular;
        capture.environmentBrdf = environment.brdf;
        capture.cloudShadow = cloudShadow;
        capture.ambientOcclusion = m_ambientOcclusion->addNone(graph);
        capture.volumetricFog = m_fog->addNone(graph);
        gi = m_gi->addTo(
            graph,
            {.frame = frame, .frameValues = uniforms, .resources = viewResources.front(), .textures = capture}
        );
    } else {
        gi = m_gi->addNone(graph);
    }
    // Виды по очереди: следующая камера рисует поверх предыдущей.
    for (std::size_t i = 0; i < frame.views.size(); ++i) {
        const ViewData& view = frame.views[i];
        EngineTextureIds textures = viewTextures[i];
        textures.ambientHarmonics = environment.harmonics;
        textures.environmentSpecular = environment.specular;
        textures.environmentBrdf = environment.brdf;
        textures.cloudShadow = cloudShadow;
        textures.giIrradiance = gi.irradiance;
        textures.giDistance = gi.distance;
        if (clouds && view.clear == CameraClear::Sky) {
            textures.clouds = m_clouds->addTo(
                graph,
                {
                    .frame = frame,
                    .view = view,
                    .motion = motions[i],
                    .target = &color,
                    .frameSize = IVec2(width, height),
                    .resources = viewResources[i],
                    .textures = textures,
                }
            );
        } else {
            textures.clouds = m_clouds->addNone(graph);
        }
        textures.volumetricFog = VolumetricFogPass::active(view.postProcess.volumetricFog, frame.fogVolumes.size())
                                     ? m_fog->addTo(
                                           graph,
                                           {
                                               .view = view,
                                               .motion = motions[i],
                                               .target = &color,
                                               .frameSize = IVec2(width, height),
                                               .temporal = taa,
                                               .resources = viewResources[i],
                                               .textures = textures,
                                           },
                                           frame.fogVolumes
                                       )
                                     : m_fog->addNone(graph);
        // Глубину непрозрачного вид рисует заранее: по ней - затенение
        // окружением, а основной проход красит каждый пиксель один раз.
        const ViewMotion* motion = velocityId ? &motions[i] : nullptr;
        opaqueDraws[i] = batchDraws(
            std::span<const DrawItem* const>(prepared[i].items).first(prepared[i].opaqueCount),
            BatchBy::Surface,
            DepthPrepass::batchFilter(frame, motion)
        );
        graph.addPass({
            .name = "prepass " + std::to_string(i),
            .color = velocityId ? RenderGraph::Target{*velocityId, i == 0 ? rhi::LoadOp::Clear : rhi::LoadOp::Load}
                                : RenderGraph::Target{},
            .depth = RenderGraph::Target{sceneDepthId, depthLoad(view.clear)},
            .clearColor = Vec4(DepthPrepass::kNoVelocity, DepthPrepass::kNoVelocity, 0.0f, 0.0f),
            .reads = textures.reads(),
            .record = [this,
                       &frame,
                       &view,
                       &opaque = opaqueDraws[i],
                       motion,
                       base = viewResources[i],
                       textures,
                       screenHeight](rhi::CommandList& commands, const RenderGraph& passes) {
                const EngineResources resources = withTextures(base, passes, textures);
                m_prepass->draw(commands, frame, opaque, motion, resources);
                m_terrain->draw(
                    commands,
                    frame,
                    terrainView(view, screenHeight),
                    motion ? MaterialPass::Velocity : MaterialPass::DepthPrepass,
                    motion ? DepthPrepass::kVelocityFormat : rhi::Format::None,
                    kDepthFormat,
                    resources
                );
            },
        });
        textures.ambientOcclusion = AmbientOcclusionPass::active(view.postProcess.ambientOcclusion)
                                        ? m_ambientOcclusion->addTo(graph, sceneDepthId, view, motions[i], taa)
                                        : m_ambientOcclusion->addNone(graph);
        const ScreenGiPass::Textures screenGi = ScreenGiPass::active(frame.gi)
                                                    ? m_screenGi->addTo(
                                                          graph,
                                                          {
                                                              .view = view,
                                                              .motion = motions[i],
                                                              .target = &color,
                                                              .depth = sceneDepthId,
                                                              .exposure = exposures[i].drawn,
                                                              .radius = frame.gi->screenRadius,
                                                              .intensity = frame.gi->screenIntensity,
                                                          }
                                                      )
                                                    : m_screenGi->addNone(graph);
        textures.screenGi = screenGi.screenGi;
        textures.surfaceDistance = screenGi.surfaceDistance;
        graph.addPass({
            .name = "view " + std::to_string(i),
            .color = {hdrId, colorLoad(view.clear)},
            .depth = RenderGraph::Target{sceneDepthId, rhi::LoadOp::Load},
            .clearColor = view.clear == CameraClear::Sky ? kSkyClearColor : view.background,
            .reads = textures.reads(),
            .record = [this,
                       &frame,
                       &view,
                       &items = prepared[i],
                       &opaque = opaqueDraws[i],
                       &particles = preparedParticles[i],
                       base = viewResources[i],
                       textures,
                       debugLines,
                       screenHeight](rhi::CommandList& commands, const RenderGraph& passes) {
                const EngineResources resources = withTextures(base, passes, textures);
                const std::span<const DrawItem* const> all(items.items);
                const std::span<const ParticleDrawItem* const> emitters(particles.items);
                const Vec3& camera = view.camera.position;
                m_meshPass->draw(commands, frame, opaque, resources);
                m_terrain->draw(
                    commands,
                    frame,
                    terrainView(view, screenHeight),
                    MaterialPass::Surface,
                    kHdrColorFormat,
                    kDepthFormat,
                    resources
                );
                m_particlePass->draw(commands, frame, emitters.first(particles.opaqueCount), resources, camera);
                if (view.clear == CameraClear::Sky) {
                    drawSky(commands, m_context, frame, resources);
                }
                m_meshPass->draw(commands, frame, separateDraws(all.subspan(items.opaqueCount)), resources);
                m_particlePass->draw(commands, frame, emitters.subspan(particles.opaqueCount), resources, camera);
                m_debugLines->draw(commands, debugLines, base.view);
            },
        });
        if (screenGi.colorHistory) {
            m_screenGi->addColorCopy(graph, hdrId, *screenGi.colorHistory);
        }
    }
    // Каждый эффект в HDR - дальше вместо кадра до него.
    RenderGraph::TextureId frameColor = hdrId;
    // Контур - до сглаживания: TAA сглаживает его вместе с кадром.
    if (OutlineEffectPass::active(effects.outline)) {
        frameColor = m_outline->addTo(graph, frameColor, sceneDepthId, frame.views.front(), effects.outline);
    }
    if (taa) {
        frameColor = m_taa->addTo(
            graph,
            {.hdr = frameColor, .velocity = *velocityId, .depth = sceneDepthId, .exposure = exposures.front().drawn},
            frame.views.front(),
            motions.front(),
            &color,
            effects.antialiasing.sharpness
        );
    }
    if (effects.depthOfField.enabled) {
        frameColor = m_dof->addTo(graph, frameColor, sceneDepthId, frame.views.front(), effects.depthOfField);
    }
    if (motionBlur) {
        frameColor = m_motionBlur->addTo(
            graph,
            {.color = frameColor, .velocity = *velocityId, .depth = sceneDepthId},
            frame.views.front(),
            motions.front(),
            effects.motionBlur
        );
    }
    // Свои эффекты игры до тональной компрессии.
    const EngineResources mainResources = viewResources.front();
    frameColor = m_postEffects->addTo(
        graph,
        frame,
        PostEffectPoint::BeforeToneMap,
        {.color = frameColor, .depth = sceneDepthId, .velocity = velocityId},
        mainResources
    );
    // Автоэкспозиция меряет кадр со всеми видами: камеры поверх друг друга
    // (руки поверх мира) видят одно и то же и привыкают вместе.
    for (std::size_t i = 0; i < frame.views.size(); ++i) {
        m_exposure->addAdaptation(graph, frame.views[i], exposures[i], frameColor, frame.deltaTime);
    }
    // Постобработка всего кадра - главной камеры, как и тональная компрессия.
    OutputEffects lens{
        .dirt = effects.lensDirt.enabled ? &frame.postProcessTextures.lensDirt : nullptr,
        .dirtIntensity = effects.lensDirt.intensity,
        .starburst = &frame.postProcessTextures.starburst,
        .starburstAngle = starburstAngle(frame.views.front()),
        .gradingLut = effects.colorGrading.enabled
                          ? &m_gradingLut->texture(effects.colorGrading, frame.postProcessTextures.colorLut)
                          : nullptr,
    };
    if (effects.bloom.enabled && effects.bloom.intensity > 0.0f) {
        lens.bloom = OutputBloom{
            .texture = m_bloom->addTo(graph, frameColor, effects.bloom),
            .settings = effects.bloom
        };
    }
    if (effects.lensFlare.enabled && effects.lensFlare.intensity > 0.0f) {
        lens.flare = m_lens->addFlare(graph, frameColor, effects.lensFlare);
    }
    if (effects.lightShafts.enabled && effects.lightShafts.intensity > 0.0f) {
        lens.shafts = m_lens
                          ->addShafts(graph, frameColor, sceneDepthId, frame, frame.views.front(), effects.lightShafts);
    }
    const ToneMapping toneMapping = frame.views.front().exposure.toneMapping;
    const auto ldrTarget = [&] {
        return graph.create({
            .width = width,
            .height = height,
            .format = kOutputColorFormat,
            .usage = rhi::kColorTarget | rhi::kSampled,
        });
    };
    // Вывод в цель размера сцены: при масштабе - промежуточная перед FSR 1.
    const RenderGraph::TextureId sceneOutput = scaled ? ldrTarget() : colorId;
    // Проходы по картинке после тональной компрессии цепочкой: каждый
    // пишет в промежуточную цель, последний - в sceneOutput.
    const bool fxaa = effects.antialiasing.mode == AntialiasingMode::Fxaa;
    const bool look = LookPass::needed(effects);
    const bool custom = std::ranges::any_of(frame.postEffects, [](const FramePostEffect& effect) {
        return effect.point == PostEffectPoint::AfterToneMap && effect.intensity > 0.0f;
    });
    RenderGraph::TextureId ldr = fxaa || look || custom ? ldrTarget() : sceneOutput;
    m_outputPass->addTo(graph, frameColor, ldr, toneMapping, lens);
    if (fxaa) {
        const RenderGraph::TextureId smoothed = look || custom ? ldrTarget() : sceneOutput;
        m_fxaa->addTo(graph, ldr, smoothed);
        ldr = smoothed;
    }
    if (custom) {
        ldr = m_postEffects->addTo(
            graph,
            frame,
            PostEffectPoint::AfterToneMap,
            {.color = ldr, .depth = sceneDepthId, .velocity = velocityId},
            mainResources,
            look ? std::nullopt : std::optional(sceneOutput)
        );
    }
    if (look) {
        m_look->addTo(graph, ldr, sceneOutput, effects, frame.time);
    }
    if (scaled) {
        m_upscalePass->addTo(graph, sceneOutput, colorId, frame.sharpness);
    }
    // Проходы владельцев видов рисуют поверх итогового кадра, в sRGB, и
    // проверяют глубину сцены. В кадре из нескольких видов глубина - уже
    // общая, поэтому проходы владельца ставят виду, который рисуется один
    // (окно сцены в редакторе).
    for (std::size_t i = 0; i < frame.views.size(); ++i) {
        const ViewData& view = frame.views[i];
        const ViewPassInput input{
            .frame = frame,
            .view = view,
            .visible = prepared[i].items,
            .viewUniforms = ownerUniforms[i],
            .color = colorId,
            .depth = sceneDepthId,
            .velocity = velocityId,
        };
        for (ViewPass* pass : view.passes) {
            pass->addTo(graph, input);
        }
    }
    m_uiPass->addTo(graph, frame, colorId);
    graph.execute(m_context.device.commands(), m_context.gpuZones);
}

} // namespace yqlora
