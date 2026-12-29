#pragma once

#include "yqlora/rhi/CommandList.hpp"
#include "yqlora/rhi/Pipeline.hpp"

#include <cstdint>

namespace yqlora::opengl {

class GlBuffer;
class GlDevice;
class GlShader;

// Команды OpenGL исполняются сразу, при вызове. Состояние GL выставляется
// целиком при каждом bindPipeline: между проходами его меняет ImGui.
class GlCommandList final : public rhi::CommandList {
public:
    explicit GlCommandList(GlDevice& device);
    ~GlCommandList() override;

    GlCommandList(const GlCommandList&) = delete;
    GlCommandList& operator=(const GlCommandList&) = delete;

    void beginRenderPass(const rhi::RenderPassDesc& desc) override;
    void endRenderPass() override;
    void setViewport(const rhi::Viewport& viewport) override;
    void setScissor(const rhi::ScissorRect& rect) override;
    void setVertexBuffer(const rhi::Buffer& buffer, std::size_t offset) override;
    void setIndexBuffer(const rhi::Buffer& buffer) override;
    void setUniformBuffer(
        std::uint32_t set,
        std::uint32_t binding,
        const rhi::Buffer& buffer,
        std::size_t offset,
        std::size_t size
    ) override;
    void setTexture(
        std::uint32_t set,
        std::uint32_t binding,
        const rhi::Texture& texture,
        const rhi::Sampler& sampler
    ) override;
    void generateMipmaps(rhi::Texture& texture) override;
    void setInstanceBuffer(const rhi::Buffer& buffer, std::size_t offset) override;
    void setSecondVertexBuffer(const rhi::Buffer& buffer, std::size_t offset) override;

    void beginGpuZone(std::string_view name) override;
    void endGpuZone() override;

protected:
    void recordBindPipeline(const rhi::Pipeline& pipeline) override;
    void recordDraw(std::uint32_t vertexCount, std::uint32_t firstVertex) override;
    void recordDrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex) override;
    void recordDrawInstanced(
        std::uint32_t vertexCount,
        std::uint32_t instanceCount,
        std::uint32_t firstVertex
    ) override;
    void recordDrawIndexedInstanced(
        std::uint32_t indexCount,
        std::uint32_t instanceCount,
        std::uint32_t firstIndex
    ) override;
    // Переходы в OpenGL делает драйвер.
    void recordTransition(rhi::Texture&, rhi::ResourceState, rhi::ResourceState) override
    {
    }

private:
    // GL_TRIANGLES или GL_LINES по топологии конвейера.
    unsigned int primitiveMode() const;
    const GlShader& shader() const;
    unsigned int slot(std::uint32_t set, std::uint32_t binding) const;
    // Атрибуты вершин по раскладке конвейера из текущего вершинного буфера.
    void applyVertexLayout();
    // Входы раскладки layout из buffer с offset; divisor 1 - по экземплярам.
    // Возвращает маску включённых входов.
    unsigned int applyAttributes(
        const rhi::VertexLayout& layout,
        const GlBuffer* buffer,
        std::size_t offset,
        unsigned int divisor
    );

    GlDevice& m_device;
    unsigned int m_vertexArray = 0;
    bool m_inPass = false;
    // Высота целей открытого прохода: в OpenGL строки идут снизу вверх.
    int m_targetHeight = 0;
    rhi::TargetFormats m_target;
    const rhi::Pipeline* m_pipeline = nullptr;
    const GlBuffer* m_vertexBuffer = nullptr;
    std::size_t m_vertexOffset = 0;
    const GlBuffer* m_instanceBuffer = nullptr;
    std::size_t m_instanceOffset = 0;
    const GlBuffer* m_secondVertexBuffer = nullptr;
    std::size_t m_secondVertexOffset = 0;
    bool m_layoutDirty = true;
    unsigned int m_enabledAttributes = 0;
};

} // namespace yqlora::opengl
