#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/GpuResourceCache.hpp"
#include "yqlora/render/GraphicsApi.hpp"
#include "yqlora/render/RenderTarget.hpp"
#include "yqlora/render/UiIntegration.hpp"
#include "yqlora/render/UiRenderer.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>
#include <optional>

namespace yqlora {

struct FrameSample;

class GpuMaterialCache;
class GpuMeshCache;
class GpuTextureCache;
class HistoryTextures;
class MotionHistory;
class PipelineCache;
class SceneRenderer;
class TransientTextures;
class BufferRing;
class UniformRing;
class Window;
struct RenderContext;
struct TextureData;

// Рендерер движка: владеет устройством одного графического API и кадром
// (показ, размер, vsync, интерфейс). Что рисуется в кадре сцены, решает
// SceneRenderer. Своих классов под API нет, бэкенд даёт только устройство и
// связку с интерфейсом.
class YQLORA_API Renderer {
public:
    // ui может быть nullptr: рендерер без интерфейса (тесты, запуск без окна
    // ImGui). Объекты устройства удаляются раньше него.
    Renderer(GraphicsApi api, std::unique_ptr<rhi::Device> device, std::unique_ptr<UiIntegration> ui);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    GraphicsApi api() const
    {
        return m_api;
    }

    rhi::Device& device() const
    {
        return *m_device;
    }

    // Для проходов владельцев видов (ViewPass): живёт, пока жив рендерер.
    const RenderContext& context() const
    {
        return *m_context;
    }

    // Рисует кадр в окно (см. SceneRenderer). На экране кадр появится после
    // present(): между ними поверх можно дорисовать интерфейс.
    void render(const FrameData& frame);

    // Рисует кадр в текстуру. Камеру кадра стоит строить с соотношением сторон цели.
    void render(const FrameData& frame, RenderTarget& target);

    std::unique_ptr<RenderTarget> createRenderTarget(int width, int height);

    // Заливает окно цветом. Нужно, когда сцена рисуется в текстуру, а окно
    // целиком занято интерфейсом.
    void clearWindow(const Vec4& color);

    // Текстура ресурса для показа в интерфейсе (превью в редакторе), с
    // цветами как в файле. Копия в видеопамяти живёт по ID и ревизии, см.
    // GpuResourceCache; брать заново каждый кадр.
    UiTexture uiTexture(ResourceId id, std::uint64_t revision, const TextureData& data);

    // Отрисовка Dear ImGui под этот графический API, см. UiRenderer.
    std::unique_ptr<UiRenderer> createUiRenderer();

    // Показывает нарисованный кадр на экране.
    void present();

    // Счётчики рисования с прошлого вызова и пришедшие замеры видеокарты -
    // в sample (FrameStats), счётчики с нуля.
    void collectStats(FrameSample& sample);

    // Мерить ли проходы временем видеокарты (статистику смотрят).
    void setGpuZones(bool enabled);

    // Размер области вывода в пикселях изменился.
    void resize(int width, int height);

    // Ждать ли обновления экрана перед показом кадра. false, если система не даёт его включить.
    bool setVsync(bool enabled);

private:
    UiIntegration& ui() const;

    GraphicsApi m_api;
    // Первым создаётся и последним удаляется: остальное - объекты устройства.
    std::unique_ptr<rhi::Device> m_device;
    std::unique_ptr<UiIntegration> m_ui;
    std::unique_ptr<UniformRing> m_uniforms;
    std::unique_ptr<BufferRing> m_vertices;
    std::unique_ptr<GpuMeshCache> m_meshes;
    std::unique_ptr<GpuTextureCache> m_textures;
    std::unique_ptr<GpuMaterialCache> m_materials;
    std::unique_ptr<PipelineCache> m_pipelines;
    std::unique_ptr<GpuResourceCache<rhi::Texture>> m_uiTextures;
    std::unique_ptr<TransientTextures> m_transients;
    std::unique_ptr<HistoryTextures> m_history;
    std::unique_ptr<MotionHistory> m_motion;
    std::unique_ptr<RenderContext> m_context;
    std::unique_ptr<SceneRenderer> m_scene;
};

// Рендерер для окна на бэкенде api (см. GraphicsBackend.hpp). Бросает
// std::runtime_error, если API не собран или не поддерживается системой.
YQLORA_API std::unique_ptr<Renderer> createRenderer(GraphicsApi api, Window& window);

} // namespace yqlora
