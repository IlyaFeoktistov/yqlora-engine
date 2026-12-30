#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/GpuResourceCache.hpp"
#include "yqlora/rhi/Device.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <tuple>
#include <utility>

namespace yqlora {

// Чем рисует материал: подмеш (вершины меша, смешивание и отсечение из
// материала), небо (треугольник на весь экран на дальней плоскости), небо в
// грань куба для освещения (вариант захвата шейдера неба) или подмеш в карту
// теней (вариант глубины, без отсечения, со сдвигом глубины карт теней).
// Частицы - квадратами из gl_VertexID или мешем, с данными экземпляров.
enum class MaterialPass : std::uint8_t {
    Surface,
    Sky,
    Capture,
    ShadowDepth,
    Particle,
    ParticleMesh,
    // Меш со скином: вариант YQLORA_SKINNED и второй поток вершин с костями.
    SkinnedSurface,
    SkinnedShadowDepth,
    // Предпроход глубины (DepthPrepass): вариант YQLORA_VELOCITY пишет ещё
    // и векторы движения, вариант глубины - только глубину. Непрозрачное
    // основного прохода (Surface) потом проходит только по равной глубине.
    Velocity,
    SkinnedVelocity,
    DepthPrepass,
    SkinnedDepthPrepass,
    // Как Surface, но без предпрохода: непрозрачное само пишет глубину
    // (грани захвата проб GI - малы, лишняя закраска дешевле второй
    // отрисовки сцены).
    DepthWritingSurface,
    SkinnedDepthWritingSurface,
    // Свой эффект постобработки: по всему кадру, без глубины.
    Post,
    // Запекание поверхности декали в слой (DecalAtlas): по всему слою, без глубины.
    Decal,
    // Облака неба (вариант YQLORA_SKY_CLOUDS) в цель облаков: по всему кадру,
    // без глубины.
    SkyClouds,
    // Меш экземплярами: вариант YQLORA_INSTANCED и данные экземпляров
    // (MeshInstance), в тех же проходах, что и обычный меш.
    InstancedSurface,
    InstancedDepthWritingSurface,
    InstancedShadowDepth,
    InstancedVelocity,
    InstancedDepthPrepass,
    // Запекание импостера (ImpostorBaker): вариант YQLORA_IMPOSTOR_CAPTURE
    // пишет поверхность вместо света, с глубиной.
    ImpostorCapture,
};

// Какие вершины у подмеша: обычные, со скином или экземплярами.
enum class MeshVertices : std::uint8_t {
    Plain,
    Skinned,
    Instanced,
};

YQLORA_API MeshVertices meshVerticesOf(const DrawItem& item);

// Проход меша (Surface, DepthWritingSurface, ShadowDepth, Velocity,
// DepthPrepass) для его вершин: со скином или экземплярами - свой вариант.
YQLORA_API MaterialPass meshPass(MaterialPass plain, MeshVertices vertices);

// Раскладка MeshInstance для конвейеров мешей экземплярами.
YQLORA_API rhi::VertexLayout meshInstanceLayout();

// Конвейеры материалов: по шейдеру и его ревизии, смешиванию, отсечению и
// форматам цели - один конвейер на состояние. Шейдер в видеопамяти - один на
// ревизию; новая ревизия даёт новые конвейеры, старые освобождаются по
// правилу GpuResourceCache.
class YQLORA_API PipelineCache {
public:
    explicit PipelineCache(rhi::Device& device);
    ~PipelineCache();

    // nullptr, если бэкенд не собрал шейдер (сообщение в логе один раз на
    // ревизию): тогда рисуется материал Error.
    const rhi::Pipeline* get(const FrameMaterial& material, MaterialPass pass, rhi::Format color, rhi::Format depth);

    void endFrame();

    std::size_t size() const
    {
        return m_pipelines.size();
    }

private:
    using Key = std::
        tuple<ResourceId, std::uint64_t, MaterialPass, MaterialBlend, MaterialCull, rhi::Format, rhi::Format>;

    struct Entry {
        std::unique_ptr<rhi::Pipeline> pipeline;
        std::uint64_t lastUsedFrame = 0;
    };

    rhi::Device& m_device;
    // Шейдер ревизии в видеопамяти с вариантами захвата и глубины, если они
    // есть. Вариант, который бэкенд не собрал, - nullptr.
    struct Shaders {
        std::unique_ptr<rhi::Shader> main;
        std::unique_ptr<rhi::Shader> capture;
        std::unique_ptr<rhi::Shader> clouds;
        std::unique_ptr<rhi::Shader> depth;
        std::unique_ptr<rhi::Shader> skinned;
        std::unique_ptr<rhi::Shader> skinnedDepth;
        std::unique_ptr<rhi::Shader> velocity;
        std::unique_ptr<rhi::Shader> skinnedVelocity;
        std::unique_ptr<rhi::Shader> instanced;
        std::unique_ptr<rhi::Shader> instancedDepth;
        std::unique_ptr<rhi::Shader> instancedVelocity;
        // Создаётся при первом запекании импостера: в обычном кадре не нужен.
        std::unique_ptr<rhi::Shader> impostor;
        bool impostorTried = false;
    };

    GpuResourceCache<Shaders> m_shaders;
    std::map<Key, Entry> m_pipelines;
    std::uint64_t m_frame = 0;
};

} // namespace yqlora
