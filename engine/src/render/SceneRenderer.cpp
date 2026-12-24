#include "yqlora/render/SceneRenderer.hpp"

#include "yqlora/render/AtmospherePass.hpp"
#include "yqlora/render/DebugLinePass.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/EnvironmentLighting.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/MeshPass.hpp"
#include "yqlora/render/OutputPass.hpp"
#include "yqlora/render/ParticlePass.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/ShadowPass.hpp"
#include "yqlora/render/SkyPass.hpp"
#include "yqlora/render/UiPass.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/UpscalePass.hpp"
#include "yqlora/render/ViewPass.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <vector>

namespace yqlora {

namespace {

// Кадр без единого вида (в сцене нет активной камеры).
const Vec4 kNoViewColor(0.0f, 0.0f, 0.0f, 1.0f);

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

// Сторона цели сцены при масштабе рендера scale.
int scaledSide(int side, float scale)
{
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(side) * scale)));
}

} // namespace

SceneRenderer::SceneRenderer(const RenderContext& context, TransientTextures& transients)
    : m_context(context)
    , m_transients(transients)
    , m_atmosphere(std::make_unique<AtmospherePass>(context))
    , m_debugLines(std::make_unique<DebugLinePass>(context))
    , m_environment(std::make_unique<EnvironmentLighting>(context))
    , m_meshPass(std::make_unique<MeshPass>(context))
    , m_particlePass(std::make_unique<ParticlePass>(context))
    , m_outputPass(std::make_unique<OutputPass>(context))
    , m_shadowPass(std::make_unique<ShadowPass>(context))
    , m_uiPass(std::make_unique<UiPass>(context))
    , m_upscalePass(std::make_unique<UpscalePass>(context))
{
}

SceneRenderer::~SceneRenderer() = default;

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
        graph.execute(m_context.device.commands());

        return;
    }

    // Свет и смешивание прозрачного считаются в линейном RGB, поэтому сцена
    // идёт в HDR-цель с глубиной итоговой цели. При масштабе рендера меньше 1
    // у сцены свои цели меньшего размера, а до итоговой кадр растягивает
    // UpscalePass; проходам владельца вида нужна глубина итоговой цели, и
    // такой кадр рисуется в полном размере.
    const bool ownerPasses = std::ranges::any_of(frame.views, [](const ViewData& view) {
        return !view.passes.empty();
    });
    const bool scaled = frame.renderScale < 1.0f && !ownerPasses;
    const int width = scaled ? scaledSide(color.desc().width, frame.renderScale) : color.desc().width;
    const int height = scaled ? scaledSide(color.desc().height, frame.renderScale) : color.desc().height;
    const RenderGraph::TextureId hdrId = graph.create({
        .width = width,
        .height = height,
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const RenderGraph::TextureId sceneDepthId = scaled ? graph.create({
                                                             .width = width,
                                                             .height = height,
                                                             .format = depth.desc().format,
                                                             .usage = rhi::kDepthTarget,
                                                         })
                                                       : depthId;
    const AtmosphereUniforms atmosphere = atmosphereUniforms(frame.environment.atmosphere);
    FrameUniforms uniforms = frameUniforms(frame);
    uniforms.environmentMaxMip = EnvironmentLighting::kMaxSpecularMip;
    const EngineResources frameResources{
        .frame = m_context.uniforms.push(uniforms),
        .atmosphere = m_context.uniforms.push(atmosphere),
        .lutSampler = &m_atmosphere->lutSampler(),
        .environmentSampler = &m_environment->sampler(),
        .shadowCompareSampler = &m_shadowPass->compareSampler(),
        .shadowDepthSampler = &m_shadowPass->depthSampler(),
    };
    const AtmospherePass::FrameLuts frameLuts = m_atmosphere->addFrame(graph, atmosphere, frameResources);

    const RenderGraph::TextureId shadowAtlas = m_shadowPass->addAtlas(graph, frame);

    // Ресурсы каждого вида: его блок View, таблицы атмосферы и тени.
    std::vector<PreparedView> prepared(frame.views.size());
    std::vector<PreparedParticles> preparedParticles(frame.views.size());
    std::vector<UniformSlice> viewUniforms(frame.views.size());
    std::vector<EngineResources> viewResources(frame.views.size(), frameResources);
    std::vector<EngineTextureIds> viewTextures(frame.views.size());
    for (std::size_t i = 0; i < frame.views.size(); ++i) {
        const ViewData& view = frame.views[i];
        prepared[i] = prepareView(frame.drawItems, frame.materials, view);
        preparedParticles[i] = prepareParticles(frame.particles, frame.materials, view);
        const Mat4 viewProjection = view.camera.projection * view.camera.view;
        viewUniforms[i] = m_context.uniforms.push(
            ViewUniforms{
                .viewProjection = viewProjection,
                .inverseViewProjection = glm::inverse(viewProjection),
                .cameraPosition = view.camera.position,
                .exposure = view.exposure.factor,
            }
        );
        viewResources[i].view = viewUniforms[i];
        const AtmospherePass::ViewLuts luts = m_atmosphere->addView(graph, atmosphere, viewResources[i], frameLuts);
        std::vector<ShadowCascade> cascades;
        const RenderGraph::TextureId shadowCascades = m_shadowPass->addCascades(graph, frame, view, cascades);
        viewResources[i].shadows = m_context.uniforms.push(shadowUniforms(frame, view, cascades));
        viewTextures[i] = {
            .transmittance = frameLuts.transmittance,
            .skyView = luts.skyView,
            .aerialPerspective = luts.aerialPerspective,
            .shadowCascades = shadowCascades,
            .shadowAtlas = shadowAtlas,
        };
    }
    // Небо для освещения - из камеры первого вида, обычно главной.
    const EnvironmentLighting::Textures
        environment = m_environment->addTo(graph, frame, viewResources.front(), viewTextures.front());

    const DebugLinePass::Lines debugLines = m_debugLines->upload(frame);
    // Виды по очереди: следующая камера рисует поверх предыдущей.
    for (std::size_t i = 0; i < frame.views.size(); ++i) {
        const ViewData& view = frame.views[i];
        EngineTextureIds textures = viewTextures[i];
        textures.ambientHarmonics = environment.harmonics;
        textures.environmentSpecular = environment.specular;
        textures.environmentBrdf = environment.brdf;
        graph.addPass({
            .name = "view " + std::to_string(i),
            .color = {hdrId, colorLoad(view.clear)},
            .depth = RenderGraph::Target{sceneDepthId, depthLoad(view.clear)},
            .clearColor = view.clear == CameraClear::Sky ? kSkyClearColor : view.background,
            .reads = textures.reads(),
            .record = [this,
                       &frame,
                       &view,
                       &items = prepared[i],
                       &particles = preparedParticles[i],
                       base = viewResources[i],
                       textures,
                       debugLines](rhi::CommandList& commands, const RenderGraph& passes) {
                const EngineResources resources = withTextures(base, passes, textures);
                const std::span<const DrawItem* const> all(items.items);
                const std::span<const ParticleDrawItem* const> emitters(particles.items);
                const Vec3& camera = view.camera.position;
                m_meshPass->draw(commands, frame, all.first(items.opaqueCount), resources);
                m_particlePass->draw(commands, frame, emitters.first(particles.opaqueCount), resources, camera);
                if (view.clear == CameraClear::Sky) {
                    drawSky(commands, m_context, frame, resources);
                }
                m_meshPass->draw(commands, frame, all.subspan(items.opaqueCount), resources);
                m_particlePass->draw(commands, frame, emitters.subspan(particles.opaqueCount), resources, camera);
                m_debugLines->draw(commands, debugLines, base.view);
            },
        });
    }
    const ToneMapping toneMapping = frame.views.front().exposure.toneMapping;
    if (scaled) {
        const RenderGraph::TextureId toneMapped = graph.create({
            .width = width,
            .height = height,
            .format = kOutputColorFormat,
            .usage = rhi::kColorTarget | rhi::kSampled,
        });
        m_outputPass->addTo(graph, hdrId, toneMapped, toneMapping);
        m_upscalePass->addTo(graph, toneMapped, colorId, frame.sharpness);
    } else {
        m_outputPass->addTo(graph, hdrId, colorId, toneMapping);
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
            .viewUniforms = viewUniforms[i],
            .color = colorId,
            .depth = depthId,
        };
        for (ViewPass* pass : view.passes) {
            pass->addTo(graph, input);
        }
    }
    m_uiPass->addTo(graph, frame, colorId);
    graph.execute(m_context.device.commands());
}

} // namespace yqlora
