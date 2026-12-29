#include "yqlora/render/Renderer.hpp"

#include "yqlora/debug/FrameStats.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/render/GpuMaterial.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/GpuTexture.hpp"
#include "yqlora/render/GraphicsBackend.hpp"
#include "yqlora/render/HistoryTextures.hpp"
#include "yqlora/render/MotionHistory.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/render/SceneRenderer.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/render/TextureSampler.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <span>
#include <stdexcept>

namespace yqlora {

namespace {

// Превью в интерфейсе - пиксели TextureData как есть, без перевода из sRGB:
// ImGui рисует в обычный буфер.
constexpr rhi::Format kUiTextureFormat = rhi::Format::Rgba8;

// Вершины кадра (отладочные линии): смещения кратны float, начальный
// объём - на несколько тысяч отрезков, дальше буфер растёт сам.
constexpr std::size_t kVertexAlignment = sizeof(float);
constexpr std::size_t kVertexCapacity = 256 * 1024;

} // namespace

Renderer::Renderer(GraphicsApi api, std::unique_ptr<rhi::Device> device, std::unique_ptr<UiIntegration> ui)
    : m_api(api)
    , m_device(std::move(device))
    , m_ui(std::move(ui))
    , m_uniforms(std::make_unique<UniformRing>(*m_device))
    , m_vertices(std::make_unique<BufferRing>(*m_device, rhi::BufferUsage::Vertex, kVertexAlignment, kVertexCapacity))
    , m_meshes(std::make_unique<GpuMeshCache>(*m_device))
    , m_textures(std::make_unique<GpuTextureCache>(*m_device))
    , m_materials(std::make_unique<GpuMaterialCache>(*m_device))
    , m_pipelines(std::make_unique<PipelineCache>(*m_device))
    , m_uiTextures(std::make_unique<GpuResourceCache<rhi::Texture>>())
    , m_transients(std::make_unique<TransientTextures>(*m_device))
    , m_history(std::make_unique<HistoryTextures>(*m_device))
    , m_motion(std::make_unique<MotionHistory>())
    , m_context(
          std::make_unique<RenderContext>(RenderContext{
              *m_device,
              *m_uniforms,
              *m_vertices,
              *m_meshes,
              *m_textures,
              *m_materials,
              *m_pipelines,
          })
      )
    , m_scene(std::make_unique<SceneRenderer>(*m_context, *m_transients, *m_history, *m_motion))
{
    if (m_device->limits().shaderTextures < kMaxShaderTextures) {
        log::warn(
            "The video card reads {} textures per shader, the engine needs {}: lit materials will not draw",
            m_device->limits().shaderTextures,
            kMaxShaderTextures
        );
    }
}

Renderer::~Renderer()
{
    // Объекты устройства удаляются раньше него.
    m_scene.reset();
    m_history.reset();
    m_transients.reset();
    m_uiTextures.reset();
    m_pipelines.reset();
    m_materials.reset();
    m_textures.reset();
    m_meshes.reset();
    m_vertices.reset();
    m_uniforms.reset();
    m_ui.reset();
    m_device.reset();
}

void Renderer::render(const FrameData& frame)
{
    // Задний буфер переходит в Present в present(): поверх ещё рисуется интерфейс.
    m_scene->draw(frame, m_device->backBuffer(), m_device->backBufferDepth(), std::nullopt);
}

void Renderer::render(const FrameData& frame, RenderTarget& target)
{
    // Цель рендера дальше читает интерфейс.
    m_scene->draw(frame, target.color(), target.depth(), rhi::ResourceState::ShaderRead);
}

std::unique_ptr<RenderTarget> Renderer::createRenderTarget(int width, int height)
{
    return std::make_unique<RenderTarget>(*m_device, m_ui.get(), width, height);
}

void Renderer::clearWindow(const Vec4& color)
{
    rhi::CommandList& commands = m_device->commands();
    commands.transition(m_device->backBuffer(), rhi::ResourceState::ColorTarget);
    commands.beginRenderPass(
        {.color = &m_device->backBuffer(), .depth = &m_device->backBufferDepth(), .clearColor = color}
    );
    commands.endRenderPass();
}

std::unique_ptr<UiRenderer> Renderer::createUiRenderer()
{
    return ui().createUiRenderer();
}

UiIntegration& Renderer::ui() const
{
    if (!m_ui) {
        throw std::logic_error("Renderer: created without an interface");
    }

    return *m_ui;
}

void Renderer::collectStats(FrameSample& sample)
{
    rhi::CommandList& commands = m_device->commands();
    sample.drawCalls += commands.drawCounters().drawCalls;
    sample.triangles += commands.drawCounters().triangles;
    commands.resetDrawCounters();
    sample.objectsDrawn += m_context->objectsDrawn;
    sample.objectsCulled += m_context->objectsCulled;
    m_context->objectsDrawn = 0;
    m_context->objectsCulled = 0;
    std::vector<rhi::GpuZoneTime> zones = m_device->takeGpuZones();
    if (!zones.empty()) {
        sample.gpuPasses.clear();
        sample.gpuMs = 0.0f;
        for (rhi::GpuZoneTime& zone : zones) {
            if (zone.depth == 0) {
                sample.gpuMs += zone.milliseconds;
            }
            sample.gpuPasses.push_back({std::move(zone.name), zone.milliseconds, zone.depth});
        }
    }
}

void Renderer::setGpuZones(bool enabled)
{
    m_context->gpuZones = enabled;
}

void Renderer::present()
{
    m_device->commands().transition(m_device->backBuffer(), rhi::ResourceState::Present);
    m_device->present();
    m_uniforms->reset();
    m_vertices->reset();
    m_meshes->endFrame();
    m_scene->endFrame();
    m_textures->endFrame();
    m_materials->endFrame();
    m_pipelines->endFrame();
    m_uiTextures->endFrame();
    m_transients->endFrame();
    m_history->endFrame();
    m_motion->endFrame();
}

UiTexture Renderer::uiTexture(ResourceId id, std::uint64_t revision, const TextureData& data)
{
    rhi::Texture& texture = m_uiTextures->get(id, revision, [&] {
        const std::vector<std::uint8_t> pixels = displayPixels(data);

        return m_device->createTexture(
            {.width = data.width, .height = data.height, .format = kUiTextureFormat, .mipmaps = data.sampling.mipmaps},
            std::as_bytes(std::span(pixels))
        );
    });

    return ui().texture(texture, samplerDesc(data.sampling));
}

bool Renderer::setVsync(bool enabled)
{
    return m_device->setVsync(enabled);
}

void Renderer::resize(int width, int height)
{
    m_device->resizeBackBuffer(width, height);
}

std::unique_ptr<Renderer> createRenderer(GraphicsApi api, Window& window)
{
    std::unique_ptr<rhi::Device> device = createDevice(api, window);
    std::unique_ptr<UiIntegration> ui = createUiIntegration(api, window, *device);

    return std::make_unique<Renderer>(api, std::move(device), std::move(ui));
}

} // namespace yqlora
