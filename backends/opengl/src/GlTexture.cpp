#include "yqlora/opengl/GlTexture.hpp"

#include "yqlora/opengl/GlDevice.hpp"

#include <glad/gl.h>

#include <stdexcept>

namespace yqlora::opengl {

namespace {

struct GlFormat {
    GLint internalFormat = GL_RGBA8;
    GLenum format = GL_RGBA;
    GLenum type = GL_UNSIGNED_BYTE;
};

GlFormat glFormat(rhi::Format format)
{
    switch (format) {
    case rhi::Format::Rgba8: return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE};
    case rhi::Format::Rgba8Srgb: return {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE};
    case rhi::Format::Rgba16Float: return {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT};
    case rhi::Format::R8: return {GL_R8, GL_RED, GL_UNSIGNED_BYTE};
    case rhi::Format::R16: return {GL_R16, GL_RED, GL_UNSIGNED_SHORT};
    case rhi::Format::R32Float: return {GL_R32F, GL_RED, GL_FLOAT};
    case rhi::Format::R32Uint: return {GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT};
    case rhi::Format::Rgba32Uint: return {GL_RGBA32UI, GL_RGBA_INTEGER, GL_UNSIGNED_INT};
    case rhi::Format::Rg16Float: return {GL_RG16F, GL_RG, GL_HALF_FLOAT};
    case rhi::Format::Depth24Stencil8: return {GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8};
    case rhi::Format::Depth32Float: return {GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT};
    // У сжатых формат и тип пикселей не нужны: данные идут блоками.
    case rhi::Format::Bc7: return {GL_COMPRESSED_RGBA_BPTC_UNORM_ARB, GL_NONE, GL_NONE};
    case rhi::Format::Bc7Srgb: return {GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM_ARB, GL_NONE, GL_NONE};
    case rhi::Format::Bc5: return {GL_COMPRESSED_RG_RGTC2, GL_NONE, GL_NONE};
    case rhi::Format::Bc4: return {GL_COMPRESSED_RED_RGTC1, GL_NONE, GL_NONE};
    case rhi::Format::None: break;
    }
    throw std::logic_error("Texture without a format");
}

GLint wrapMode(rhi::Wrap wrap)
{
    switch (wrap) {
    case rhi::Wrap::Repeat: return GL_REPEAT;
    case rhi::Wrap::Clamp: return GL_CLAMP_TO_EDGE;
    case rhi::Wrap::Mirror: return GL_MIRRORED_REPEAT;
    }

    return GL_REPEAT;
}

GLint minFilter(const rhi::SamplerDesc& sampling)
{
    if (sampling.filter == rhi::Filter::Nearest) {
        return sampling.mipmaps ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
    }

    return sampling.mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
}

GLint magFilter(const rhi::SamplerDesc& sampling)
{
    return sampling.filter == rhi::Filter::Nearest ? GL_NEAREST : GL_LINEAR;
}

} // namespace

GlTexture::GlTexture(GlDevice& device, const rhi::TextureDesc& desc, std::span<const std::byte> pixels)
    : rhi::Texture(desc)
    , m_device(device)
{
    const GlFormat format = glFormat(desc.format);
    const GLenum bindTarget = target();
    glGenTextures(1, &m_texture);
    {
        const ScopedTextureBinding binding(bindTarget, m_texture);
        if (desc.array) {
            if (rhi::isBlockFormat(desc.format)) {
                throw std::logic_error("A texture array is not compressed");
            }
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            // Все мипы сразу: в слои рисуют до того, как строят их мипы.
            for (int level = 0; level < rhi::mipLevelCount(desc); ++level) {
                const int width = rhi::mipSize(desc.width, level);
                const int height = rhi::mipSize(desc.height, level);
                const std::size_t size = rhi::levelByteSize(desc.format, width, height) * desc.depth;
                const bool hasPixels = level == 0 && pixels.size() >= size;
                glTexImage3D(
                    GL_TEXTURE_2D_ARRAY,
                    level,
                    format.internalFormat,
                    width,
                    height,
                    desc.depth,
                    0,
                    format.format,
                    format.type,
                    hasPixels ? pixels.data() : nullptr
                );
            }
        } else if (desc.volume) {
            const std::size_t size = rhi::levelByteSize(desc.format, desc.width, desc.height) * desc.depth;
            glTexImage3D(
                GL_TEXTURE_3D,
                0,
                format.internalFormat,
                desc.width,
                desc.height,
                desc.depth,
                0,
                format.format,
                format.type,
                pixels.size() >= size ? pixels.data() : nullptr
            );
        } else {
            // Строки в pixels плотные; по умолчанию OpenGL ждёт строки по 4 байта.
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            // Строки идут сверху вниз и попадают в текстуру первой строкой при v = 0:
            // это и есть uv0 = (0, 0) в левом верхнем углу, переворачивать не нужно.
            // У кубической - каждая грань, пикселей нет: её рисуют.
            const int faces = desc.cube ? rhi::kCubeFaces : 1;
            // Готовые мипы - все уровни из пикселей, иначе только первый.
            const int levels = desc.mipsInPixels ? rhi::mipLevelCount(desc) : 1;
            std::size_t offset = 0;
            for (int face = 0; face < faces; ++face) {
                const GLenum faceTarget = desc.cube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(face)
                                                    : GL_TEXTURE_2D;
                for (int level = 0; level < levels; ++level) {
                    const int width = rhi::mipSize(desc.width, level);
                    const int height = rhi::mipSize(desc.height, level);
                    const std::size_t size = rhi::levelByteSize(desc.format, width, height);
                    const bool hasPixels = !desc.cube && offset + size <= pixels.size();
                    const void* data = hasPixels ? pixels.data() + offset : nullptr;
                    if (rhi::isBlockFormat(desc.format)) {
                        if (!hasPixels) {
                            throw std::logic_error("A compressed texture needs all its pixels");
                        }
                        glCompressedTexImage2D(
                            faceTarget,
                            level,
                            static_cast<GLenum>(format.internalFormat),
                            width,
                            height,
                            0,
                            static_cast<GLsizei>(size),
                            data
                        );
                    } else {
                        glTexImage2D(
                            faceTarget,
                            level,
                            format.internalFormat,
                            width,
                            height,
                            0,
                            format.format,
                            format.type,
                            data
                        );
                    }
                    offset += size;
                }
            }
        }
        if (desc.mipmaps && !desc.mipsInPixels) {
            glGenerateMipmap(bindTarget);
        }
        // Сэмплер с мипмапами читает мипы, только если они есть (контракт
        // rhi::SamplerDesc): без этого OpenGL считал бы текстуру без мипов
        // неполной и читал бы нули.
        glTexParameteri(bindTarget, GL_TEXTURE_MAX_LEVEL, rhi::mipLevelCount(desc) - 1);
    }
    // Без мипмапов фильтр по умолчанию (с мипмапами) делает текстуру неполной.
    setOwnSampling({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = desc.mipmaps});
}

unsigned int GlTexture::target() const
{
    if (desc().volume) {
        return GL_TEXTURE_3D;
    }
    if (desc().array) {
        return GL_TEXTURE_2D_ARRAY;
    }

    return desc().cube ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
}

GlTexture::GlTexture(GlDevice& device, const rhi::TextureDesc& desc, BackBufferTag)
    : rhi::Texture(desc)
    , m_device(device)
{
}

std::unique_ptr<GlTexture> GlTexture::backBuffer(GlDevice& device, const rhi::TextureDesc& desc)
{
    return std::unique_ptr<GlTexture>(new GlTexture(device, desc, BackBufferTag{}));
}

GlTexture::~GlTexture()
{
    if (m_texture != 0) {
        m_device.forgetFramebuffers(m_texture);
        glDeleteTextures(1, &m_texture);
    }
}

void GlTexture::write(const rhi::TextureRegion& region, std::span<const std::byte> pixels)
{
    const rhi::TextureDesc& textureDesc = desc();
    if (rhi::isBlockFormat(textureDesc.format) || textureDesc.cube || textureDesc.volume || isBackBuffer()) {
        throw std::logic_error("writeTexture: only flat textures and arrays without compression");
    }
    if (!rhi::regionInside(textureDesc, region)
        || pixels.size() < rhi::levelByteSize(textureDesc.format, region.width, region.height)) {
        throw std::logic_error("writeTexture: the region is outside the texture or the pixels are short");
    }
    const GlFormat format = glFormat(textureDesc.format);
    const ScopedTextureBinding binding(target(), m_texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (textureDesc.array) {
        glTexSubImage3D(
            GL_TEXTURE_2D_ARRAY,
            0,
            region.x,
            region.y,
            region.layer,
            region.width,
            region.height,
            1,
            format.format,
            format.type,
            pixels.data()
        );
    } else {
        glTexSubImage2D(
            GL_TEXTURE_2D,
            0,
            region.x,
            region.y,
            region.width,
            region.height,
            format.format,
            format.type,
            pixels.data()
        );
    }
}

void GlTexture::setOwnSampling(const rhi::SamplerDesc& sampling)
{
    const GLenum bindTarget = target();
    const ScopedTextureBinding binding(bindTarget, m_texture);
    glTexParameteri(bindTarget, GL_TEXTURE_WRAP_S, wrapMode(sampling.wrap));
    glTexParameteri(bindTarget, GL_TEXTURE_WRAP_T, wrapMode(sampling.wrap));
    glTexParameteri(bindTarget, GL_TEXTURE_WRAP_R, wrapMode(sampling.wrap));
    glTexParameteri(bindTarget, GL_TEXTURE_MIN_FILTER, minFilter(sampling));
    glTexParameteri(bindTarget, GL_TEXTURE_MAG_FILTER, magFilter(sampling));
}

ScopedTextureBinding::ScopedTextureBinding(unsigned int target, unsigned int texture)
    : m_target(target)
{
    GLint previous = 0;
    GLenum binding = GL_TEXTURE_BINDING_2D;
    if (target == GL_TEXTURE_CUBE_MAP) {
        binding = GL_TEXTURE_BINDING_CUBE_MAP;
    } else if (target == GL_TEXTURE_3D) {
        binding = GL_TEXTURE_BINDING_3D;
    } else if (target == GL_TEXTURE_2D_ARRAY) {
        binding = GL_TEXTURE_BINDING_2D_ARRAY;
    }
    glGetIntegerv(binding, &previous);
    m_previous = static_cast<unsigned int>(previous);
    glBindTexture(target, texture);
}

ScopedTextureBinding::~ScopedTextureBinding()
{
    glBindTexture(m_target, m_previous);
}

GlSampler::GlSampler(const rhi::SamplerDesc& desc)
    : rhi::Sampler(desc)
{
    glGenSamplers(1, &m_sampler);
    glSamplerParameteri(m_sampler, GL_TEXTURE_WRAP_S, wrapMode(desc.wrap));
    glSamplerParameteri(m_sampler, GL_TEXTURE_WRAP_T, wrapMode(desc.wrap));
    glSamplerParameteri(m_sampler, GL_TEXTURE_WRAP_R, wrapMode(desc.wrap));
    glSamplerParameteri(m_sampler, GL_TEXTURE_MIN_FILTER, minFilter(desc));
    glSamplerParameteri(m_sampler, GL_TEXTURE_MAG_FILTER, magFilter(desc));
    if (desc.compare) {
        // Обратная глубина не используется: ближе - меньше, свет доходит,
        // если глубина точки не больше записанной.
        glSamplerParameteri(m_sampler, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glSamplerParameteri(m_sampler, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    }
}

GlSampler::~GlSampler()
{
    glDeleteSamplers(1, &m_sampler);
}

} // namespace yqlora::opengl
