#include "yqlora/opengl/GlCommandList.hpp"

#include "yqlora/opengl/GlBuffer.hpp"
#include "yqlora/opengl/GlDevice.hpp"
#include "yqlora/opengl/GlShader.hpp"
#include "yqlora/opengl/GlTexture.hpp"

#include <glad/gl.h>

#include <stdexcept>
#include <string>

namespace yqlora::opengl {

namespace {

GLint componentCount(rhi::VertexFormat format)
{
    switch (format) {
    case rhi::VertexFormat::Float2: return 2;
    case rhi::VertexFormat::Float3: return 3;
    case rhi::VertexFormat::Float4: return 4;
    }

    return 0;
}

void requireThat(bool condition, const char* message)
{
    if (!condition) {
        throw std::logic_error(message);
    }
}

} // namespace

GlCommandList::GlCommandList(GlDevice& device)
    : m_device(device)
{
    // Core profile не рисует без привязанного VAO, даже если атрибутов нет.
    glGenVertexArrays(1, &m_vertexArray);
}

GlCommandList::~GlCommandList()
{
    glDeleteVertexArrays(1, &m_vertexArray);
}

void GlCommandList::beginRenderPass(const rhi::RenderPassDesc& desc)
{
    requireThat(!m_inPass, "beginRenderPass: the previous pass is not ended");
    requireThat(desc.color != nullptr || desc.depth != nullptr, "beginRenderPass: no target");
    const auto* color = static_cast<const GlTexture*>(desc.color);
    const auto* depth = static_cast<const GlTexture*>(desc.depth);

    GLuint framebuffer = 0;
    if (color && color->isBackBuffer()) {
        requireThat(!depth || depth->isBackBuffer(), "beginRenderPass: the back buffer has its own depth");
    } else {
        framebuffer = m_device.framebuffer(color, depth, desc.colorLayer, desc.colorMip);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glBindVertexArray(m_vertexArray);
    const rhi::TextureDesc& size = color ? color->desc() : depth->desc();
    m_targetHeight = rhi::mipSize(size.height, desc.colorMip);
    glViewport(0, 0, rhi::mipSize(size.width, desc.colorMip), m_targetHeight);
    // Интерфейс оставляет включённым обрезание по прямоугольнику.
    glDisable(GL_SCISSOR_TEST);

    GLbitfield clear = 0;
    if (color && desc.colorLoad == rhi::LoadOp::Clear) {
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearColor(desc.clearColor.r, desc.clearColor.g, desc.clearColor.b, desc.clearColor.a);
        clear |= GL_COLOR_BUFFER_BIT;
    }
    if (depth && desc.depthLoad == rhi::LoadOp::Clear) {
        // Запись глубины выключенная прошлым конвейером не дала бы её стереть.
        glDepthMask(GL_TRUE);
        glClearDepth(desc.clearDepth);
        clear |= GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT;
    }
    if (clear != 0) {
        glClear(clear);
    }

    m_inPass = true;
    m_target = {color ? color->desc().format : rhi::Format::None, depth ? depth->desc().format : rhi::Format::None, 1};
    m_pipeline = nullptr;
    m_vertexBuffer = nullptr;
    m_instanceBuffer = nullptr;
    m_secondVertexBuffer = nullptr;
}

void GlCommandList::endRenderPass()
{
    requireThat(m_inPass, "endRenderPass: no pass is open");
    m_inPass = false;
    m_pipeline = nullptr;
    // Интерфейс рисует в окно и ждёт привязанным framebuffer 0.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void GlCommandList::setViewport(const rhi::Viewport& viewport)
{
    requireThat(m_inPass, "setViewport: outside a render pass");
    glViewport(viewport.x, viewport.y, viewport.width, viewport.height);
}

void GlCommandList::setScissor(const rhi::ScissorRect& rect)
{
    requireThat(m_inPass, "setScissor: outside a render pass");
    glEnable(GL_SCISSOR_TEST);
    glScissor(rect.x, m_targetHeight - rect.y - rect.height, rect.width, rect.height);
}

void GlCommandList::beginGpuZone(std::string_view name)
{
    m_device.gpuTimers().begin(name);
}

void GlCommandList::endGpuZone()
{
    m_device.gpuTimers().end();
}

void GlCommandList::recordBindPipeline(const rhi::Pipeline& pipeline)
{
    requireThat(m_inPass, "bindPipeline: outside a render pass");
    const rhi::PipelineDesc& desc = pipeline.desc();
    rhi::checkPipelineTarget(desc, m_target);

    glUseProgram(static_cast<const GlShader&>(*desc.shader).program());
    if (desc.depthTest) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(desc.depthCompare == rhi::CompareOp::LessEqual ? GL_LEQUAL : GL_LESS);
    } else {
        glDisable(GL_DEPTH_TEST);
    }
    glDepthMask(desc.depthWrite ? GL_TRUE : GL_FALSE);
    if (desc.depthBias != rhi::DepthBias{}) {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(desc.depthBias.slope, desc.depthBias.constant);
    } else {
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    if (desc.cull == rhi::CullMode::Back) {
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);
    } else {
        glDisable(GL_CULL_FACE);
    }
    if (desc.blend == rhi::BlendMode::Alpha) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else if (desc.blend == rhi::BlendMode::Additive) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ZERO, GL_ONE);
    } else {
        glDisable(GL_BLEND);
    }

    m_pipeline = &pipeline;
    m_layoutDirty = true;
}

void GlCommandList::setVertexBuffer(const rhi::Buffer& buffer, std::size_t offset)
{
    m_vertexBuffer = &static_cast<const GlBuffer&>(buffer);
    m_vertexOffset = offset;
    m_layoutDirty = true;
}

void GlCommandList::setIndexBuffer(const rhi::Buffer& buffer)
{
    // Привязка индексов - часть состояния VAO, он привязан с начала прохода.
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, static_cast<const GlBuffer&>(buffer).id());
}

void GlCommandList::setUniformBuffer(
    std::uint32_t set,
    std::uint32_t binding,
    const rhi::Buffer& buffer,
    std::size_t offset,
    std::size_t size
)
{
    requireThat(offset % m_device.limits().uniformOffsetAlignment == 0, "setUniformBuffer: unaligned offset");
    glBindBufferRange(
        GL_UNIFORM_BUFFER,
        slot(set, binding),
        static_cast<const GlBuffer&>(buffer).id(),
        static_cast<GLintptr>(offset),
        static_cast<GLsizeiptr>(size)
    );
}

void GlCommandList::setTexture(
    std::uint32_t set,
    std::uint32_t binding,
    const rhi::Texture& texture,
    const rhi::Sampler& sampler
)
{
    const unsigned int unit = slot(set, binding);
    const auto& glTexture = static_cast<const GlTexture&>(texture);
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(glTexture.target(), glTexture.id());
    glBindSampler(unit, static_cast<const GlSampler&>(sampler).id());
}

void GlCommandList::generateMipmaps(rhi::Texture& texture)
{
    requireThat(!m_inPass, "generateMipmaps: inside a render pass");
    const auto& glTexture = static_cast<const GlTexture&>(texture);
    const ScopedTextureBinding binding(glTexture.target(), glTexture.id());
    glGenerateMipmap(glTexture.target());
}

unsigned int GlCommandList::applyAttributes(
    const rhi::VertexLayout& layout,
    const GlBuffer* buffer,
    std::size_t offset,
    unsigned int divisor
)
{
    unsigned int enabled = 0;
    if (layout.attributes.empty()) {
        return enabled;
    }
    glBindBuffer(GL_ARRAY_BUFFER, buffer->id());
    for (const rhi::VertexAttribute& attribute : layout.attributes) {
        glEnableVertexAttribArray(attribute.location);
        glVertexAttribPointer(
            attribute.location,
            componentCount(attribute.format),
            GL_FLOAT,
            GL_FALSE,
            static_cast<GLsizei>(layout.stride),
            reinterpret_cast<const void*>(offset + attribute.offset)
        );
        // Делитель - состояние входа: вход вершин после входа экземпляров
        // с тем же номером вернул бы данные экземпляра.
        glVertexAttribDivisor(attribute.location, divisor);
        enabled |= 1U << attribute.location;
    }

    return enabled;
}

void GlCommandList::setSecondVertexBuffer(const rhi::Buffer& buffer, std::size_t offset)
{
    m_secondVertexBuffer = &static_cast<const GlBuffer&>(buffer);
    m_secondVertexOffset = offset;
    m_layoutDirty = true;
}

void GlCommandList::setInstanceBuffer(const rhi::Buffer& buffer, std::size_t offset)
{
    m_instanceBuffer = &static_cast<const GlBuffer&>(buffer);
    m_instanceOffset = offset;
    m_layoutDirty = true;
}

void GlCommandList::recordDrawInstanced(
    std::uint32_t vertexCount,
    std::uint32_t instanceCount,
    std::uint32_t firstVertex
)
{
    applyVertexLayout();
    glDrawArraysInstanced(
        primitiveMode(),
        static_cast<GLint>(firstVertex),
        static_cast<GLsizei>(vertexCount),
        static_cast<GLsizei>(instanceCount)
    );
}

void GlCommandList::recordDrawIndexedInstanced(
    std::uint32_t indexCount,
    std::uint32_t instanceCount,
    std::uint32_t firstIndex
)
{
    applyVertexLayout();
    const auto offset = static_cast<std::uintptr_t>(firstIndex) * sizeof(std::uint32_t);
    glDrawElementsInstanced(
        primitiveMode(),
        static_cast<GLsizei>(indexCount),
        GL_UNSIGNED_INT,
        reinterpret_cast<const void*>(offset),
        static_cast<GLsizei>(instanceCount)
    );
}

void GlCommandList::recordDraw(std::uint32_t vertexCount, std::uint32_t firstVertex)
{
    applyVertexLayout();
    glDrawArrays(primitiveMode(), static_cast<GLint>(firstVertex), static_cast<GLsizei>(vertexCount));
}

void GlCommandList::recordDrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex)
{
    applyVertexLayout();
    const auto offset = static_cast<std::uintptr_t>(firstIndex) * sizeof(std::uint32_t);
    glDrawElements(
        primitiveMode(),
        static_cast<GLsizei>(indexCount),
        GL_UNSIGNED_INT,
        reinterpret_cast<const void*>(offset)
    );
}

unsigned int GlCommandList::primitiveMode() const
{
    return m_pipeline->desc().topology == rhi::Topology::Lines ? GL_LINES : GL_TRIANGLES;
}

const GlShader& GlCommandList::shader() const
{
    requireThat(m_pipeline != nullptr, "No pipeline is bound");

    return static_cast<const GlShader&>(*m_pipeline->desc().shader);
}

unsigned int GlCommandList::slot(std::uint32_t set, std::uint32_t binding) const
{
    const std::optional<unsigned int> found = shader().slot({set, binding});
    if (!found) {
        throw std::logic_error(
            "Shader '" + shader().desc().name + "' has no resource at set " + std::to_string(set) + ", binding "
            + std::to_string(binding)
        );
    }

    return *found;
}

void GlCommandList::applyVertexLayout()
{
    requireThat(m_inPass && m_pipeline != nullptr, "draw: no pipeline is bound");
    if (!m_layoutDirty) {
        return;
    }
    const rhi::PipelineDesc& desc = m_pipeline->desc();
    requireThat(desc.vertexLayout.attributes.empty() || m_vertexBuffer != nullptr, "draw: no vertex buffer");
    requireThat(desc.instanceLayout.attributes.empty() || m_instanceBuffer != nullptr, "draw: no instance buffer");
    requireThat(
        desc.secondVertexLayout.attributes.empty() || m_secondVertexBuffer != nullptr,
        "draw: no second vertex buffer"
    );

    const unsigned int
        enabled = applyAttributes(desc.vertexLayout, m_vertexBuffer, m_vertexOffset, 0)
                  | applyAttributes(desc.instanceLayout, m_instanceBuffer, m_instanceOffset, 1)
                  | applyAttributes(desc.secondVertexLayout, m_secondVertexBuffer, m_secondVertexOffset, 0);
    // Входы прошлой раскладки, которых в этой нет.
    for (unsigned int location = 0; (m_enabledAttributes >> location) != 0U; ++location) {
        if ((m_enabledAttributes & ~enabled & (1U << location)) != 0U) {
            glDisableVertexAttribArray(location);
        }
    }
    m_enabledAttributes = enabled;
    m_layoutDirty = false;
}

} // namespace yqlora::opengl
