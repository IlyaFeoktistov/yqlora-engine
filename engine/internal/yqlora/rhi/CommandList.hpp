#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/rhi/Pipeline.hpp"
#include "yqlora/rhi/RhiTypes.hpp"
#include "yqlora/rhi/Texture.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace yqlora::rhi {

class Buffer;
class Pipeline;

// Прямоугольник цели в пикселях; x, y - угол, с которого у цели начинаются
// координаты текстуры (0, 0).
struct Viewport {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// Прямоугольник обрезки в пикселях от левого верхнего угла цели, такой,
// как картинка видна: у разных API строки цели идут в разные стороны, это
// дело бэкенда.
struct ScissorRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// Цели прохода. Вложения одного размера; глубины может не быть, цвета
// тоже (проход только с глубиной: карты теней), но не обоих сразу.
struct RenderPassDesc {
    Texture* color = nullptr;
    Texture* depth = nullptr;
    // Куда рисовать в цвет: слой (грань кубической текстуры 0..5 или срез
    // объёмной) и мип. Область вывода - весь этот мип; глубина тогда не
    // задаётся.
    int colorLayer = 0;
    int colorMip = 0;
    LoadOp colorLoad = LoadOp::Clear;
    LoadOp depthLoad = LoadOp::Clear;
    Vec4 clearColor{0.0f, 0.0f, 0.0f, 1.0f};
    float clearDepth = 1.0f;
};

// Команды кадра. Порядок вызовов:
//   transition целей -> beginRenderPass -> (bindPipeline -> ресурсы -> draw)* -> endRenderPass
// После bindPipeline все ресурсы задаются заново: у разных конвейеров разная
// раскладка привязок. Объекты, на которые ссылаются команды, должны жить до
// конца кадра (см. Device).
class CommandList {
public:
    virtual ~CommandList() = default;

    // Переводит текстуру в состояние state; в то же состояние - ничего не делает.
    // Вне прохода: вложения открытого прохода состояния не меняют.
    void transition(Texture& texture, ResourceState state)
    {
        if (texture.m_state == state) {
            return;
        }
        recordTransition(texture, texture.m_state, state);
        texture.m_state = state;
    }

    // Вложения - в состояниях ColorTarget и DepthTarget. Область вывода - вся
    // цель, очистка - тоже вся цель.
    virtual void beginRenderPass(const RenderPassDesc& desc) = 0;
    // Область вывода внутри открытого прохода: часть цели (каскад или плитка
    // атласа теней). До конца прохода или до следующего вызова.
    virtual void setViewport(const Viewport& viewport) = 0;
    // Рисуется только внутри rect (в пределах цели). До конца прохода или
    // до следующего вызова; каждый проход начинается без обрезки.
    virtual void setScissor(const ScissorRect& rect) = 0;
    virtual void endRenderPass() = 0;

    // Конвейер с форматами открытого прохода (checkPipelineTarget).
    void bindPipeline(const Pipeline& pipeline)
    {
        m_topology = pipeline.desc().topology;
        recordBindPipeline(pipeline);
    }

    // Вершины - с offset байт от начала буфера.
    virtual void setVertexBuffer(const Buffer& buffer, std::size_t offset = 0) = 0;
    virtual void setIndexBuffer(const Buffer& buffer) = 0;
    // Данные экземпляров (PipelineDesc::instanceLayout) - с offset байт от
    // начала буфера.
    virtual void setInstanceBuffer(const Buffer& buffer, std::size_t offset = 0) = 0;
    // Второй поток вершин (PipelineDesc::secondVertexLayout) - с offset байт
    // от начала буфера.
    virtual void setSecondVertexBuffer(const Buffer& buffer, std::size_t offset = 0) = 0;

    // offset кратно DeviceLimits::uniformOffsetAlignment.
    virtual void setUniformBuffer(
        std::uint32_t set,
        std::uint32_t binding,
        const Buffer& buffer,
        std::size_t offset,
        std::size_t size
    ) = 0;

    // Текстура в состоянии ShaderRead.
    virtual void setTexture(
        std::uint32_t set,
        std::uint32_t binding,
        const Texture& texture,
        const Sampler& sampler
    ) = 0;

    // Мипы 1..N текстуры с мипмапами из мипа 0 (у кубической - каждой грани).
    // Вне прохода; состояние текстуры не меняется.
    virtual void generateMipmaps(Texture& texture) = 0;

    // Треугольники.
    void draw(std::uint32_t vertexCount, std::uint32_t firstVertex = 0)
    {
        count(vertexCount, 1);
        recordDraw(vertexCount, firstVertex);
    }

    void drawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex = 0)
    {
        count(indexCount, 1);
        recordDrawIndexed(indexCount, firstIndex);
    }

    // Те же треугольники instanceCount раз: экземпляр i берёт i-ю запись
    // буфера экземпляров. Конвейеру с instanceLayout нужен setInstanceBuffer.
    void drawInstanced(std::uint32_t vertexCount, std::uint32_t instanceCount, std::uint32_t firstVertex = 0)
    {
        count(vertexCount, instanceCount);
        recordDrawInstanced(vertexCount, instanceCount, firstVertex);
    }

    void drawIndexedInstanced(std::uint32_t indexCount, std::uint32_t instanceCount, std::uint32_t firstIndex = 0)
    {
        count(indexCount, instanceCount);
        recordDrawIndexedInstanced(indexCount, instanceCount, firstIndex);
    }

    // Замер времени видеокарты на команды между beginGpuZone и endGpuZone
    // (зоны вкладываются). Результат приходит кадрами позже
    // (Device::takeGpuZones): видеокарту никто не ждёт.
    virtual void beginGpuZone(std::string_view name) = 0;
    virtual void endGpuZone() = 0;

    // Вызовы рисования и треугольники с прошлого resetDrawCounters.
    const DrawCounters& drawCounters() const
    {
        return m_counters;
    }

    void resetDrawCounters()
    {
        m_counters = {};
    }

protected:
    virtual void recordTransition(Texture& texture, ResourceState from, ResourceState to) = 0;
    virtual void recordBindPipeline(const Pipeline& pipeline) = 0;
    virtual void recordDraw(std::uint32_t vertexCount, std::uint32_t firstVertex) = 0;
    virtual void recordDrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex) = 0;
    virtual void recordDrawInstanced(
        std::uint32_t vertexCount,
        std::uint32_t instanceCount,
        std::uint32_t firstVertex
    ) = 0;
    virtual void recordDrawIndexedInstanced(
        std::uint32_t indexCount,
        std::uint32_t instanceCount,
        std::uint32_t firstIndex
    ) = 0;

private:
    void count(std::uint32_t vertices, std::uint32_t instances)
    {
        ++m_counters.drawCalls;
        if (m_topology == Topology::Triangles) {
            m_counters.triangles += std::uint64_t{vertices} / 3 * instances;
        }
    }

    DrawCounters m_counters{};
    Topology m_topology = Topology::Triangles;
};

} // namespace yqlora::rhi
