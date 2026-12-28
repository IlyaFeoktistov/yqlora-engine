#include "yqlora/opengl/GlBuffer.hpp"

#include <glad/gl.h>

#include <cstring>
#include <stdexcept>

namespace yqlora::opengl {

// Данные идут через GL_COPY_WRITE_BUFFER: привязка индексного буфера к
// GL_ELEMENT_ARRAY_BUFFER поменяла бы привязанный сейчас VAO.
GlBuffer::GlBuffer(const rhi::BufferDesc& desc, std::span<const std::byte> data)
    : rhi::Buffer(desc)
{
    glGenBuffers(1, &m_buffer);
    glBindBuffer(GL_COPY_WRITE_BUFFER, m_buffer);
    glBufferData(
        GL_COPY_WRITE_BUFFER,
        static_cast<GLsizeiptr>(desc.size),
        data.empty() ? nullptr : data.data(),
        desc.dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW
    );
    glBindBuffer(GL_COPY_WRITE_BUFFER, 0);
}

GlBuffer::~GlBuffer()
{
    glDeleteBuffers(1, &m_buffer);
}

void GlBuffer::write(std::size_t offset, std::span<const std::byte> data)
{
    if (!desc().dynamic) {
        throw std::logic_error("Writing into a buffer that is not dynamic");
    }
    if (data.empty()) {
        return;
    }
    // Без синхронизации: glBufferSubData в буфер, который читают
    // записанные команды, ждал бы видеокарту на каждой записи.
    glBindBuffer(GL_COPY_WRITE_BUFFER, m_buffer);
    void* mapped = glMapBufferRange(
        GL_COPY_WRITE_BUFFER,
        static_cast<GLintptr>(offset),
        static_cast<GLsizeiptr>(data.size()),
        GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_INVALIDATE_RANGE_BIT
    );
    std::memcpy(mapped, data.data(), data.size());
    glUnmapBuffer(GL_COPY_WRITE_BUFFER);
    glBindBuffer(GL_COPY_WRITE_BUFFER, 0);
}

} // namespace yqlora::opengl
