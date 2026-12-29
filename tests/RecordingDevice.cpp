#include "RecordingDevice.hpp"

#include <algorithm>
#include <stdexcept>

namespace yqlora::test {

namespace {

void requireThat(bool condition, const char* message)
{
    if (!condition) {
        throw std::logic_error(message);
    }
}

bool hasUsage(const rhi::TextureDesc& desc, unsigned usage)
{
    return (desc.usage & usage) != 0U;
}

} // namespace

RecordingBuffer::RecordingBuffer(const rhi::BufferDesc& desc, std::span<const std::byte> data)
    : rhi::Buffer(desc)
    , bytes(desc.size)
{
    requireThat(data.size() <= desc.size, "createBuffer: data is larger than the buffer");
    std::ranges::copy(data, bytes.begin());
}

void RecordingBuffer::write(std::size_t offset, std::span<const std::byte> data)
{
    requireThat(desc().dynamic, "write: the buffer is not dynamic");
    requireThat(offset + data.size() <= bytes.size(), "write: past the end of the buffer");
    std::ranges::copy(data, bytes.begin() + static_cast<std::ptrdiff_t>(offset));
}

void RecordingCommandList::beginRenderPass(const rhi::RenderPassDesc& desc)
{
    requireThat(!m_inPass, "beginRenderPass: the previous pass is not ended");
    requireThat(desc.color != nullptr || desc.depth != nullptr, "beginRenderPass: no target");
    if (desc.color) {
        requireThat(desc.color->state() == rhi::ResourceState::ColorTarget, "beginRenderPass: colour is not a target");
        requireThat(!rhi::isDepthFormat(desc.color->desc().format), "beginRenderPass: colour has a depth format");
        const rhi::TextureDesc& color = desc.color->desc();
        requireThat(
            desc.colorLayer >= 0
                && desc.colorLayer
                       < (color.cube                    ? rhi::kCubeFaces
                          : color.volume || color.array ? color.depth
                                                        : 1),
            "beginRenderPass: no such layer"
        );
        requireThat(desc.colorMip >= 0 && desc.colorMip < rhi::mipLevelCount(color), "beginRenderPass: no such mip");
    }
    requireThat(
        !desc.depth || (desc.colorLayer == 0 && desc.colorMip == 0),
        "beginRenderPass: depth with a layer or mip"
    );
    if (desc.depth) {
        requireThat(desc.depth->state() == rhi::ResourceState::DepthTarget, "beginRenderPass: depth is not a target");
        requireThat(rhi::isDepthFormat(desc.depth->desc().format), "beginRenderPass: depth has a colour format");
        requireThat(
            !desc.color
                || (desc.depth->desc().width == desc.color->desc().width
                    && desc.depth->desc().height == desc.color->desc().height),
            "beginRenderPass: attachments differ in size"
        );
    }
    const rhi::TextureDesc& size = desc.color ? desc.color->desc() : desc.depth->desc();
    m_width = rhi::mipSize(size.width, desc.colorMip);
    m_height = rhi::mipSize(size.height, desc.colorMip);
    m_inPass = true;
    m_target = {
        desc.color ? desc.color->desc().format : rhi::Format::None,
        desc.depth ? desc.depth->desc().format : rhi::Format::None,
        1,
    };
    m_pipeline = nullptr;
    m_device.recorded.push_back({CommandKind::BeginPass});
}

void RecordingCommandList::endRenderPass()
{
    requireThat(m_inPass, "endRenderPass: no pass is open");
    m_inPass = false;
    m_pipeline = nullptr;
    m_device.recorded.push_back({CommandKind::EndPass});
}

void RecordingCommandList::setViewport(const rhi::Viewport& viewport)
{
    requireThat(m_inPass, "setViewport: outside a render pass");
    requireThat(
        viewport.x >= 0 && viewport.y >= 0 && viewport.width > 0 && viewport.height > 0
            && viewport.x + viewport.width <= m_width && viewport.y + viewport.height <= m_height,
        "setViewport: outside the target"
    );
    m_device.recorded.push_back({CommandKind::SetViewport});
}

void RecordingCommandList::setScissor(const rhi::ScissorRect& rect)
{
    requireThat(m_inPass, "setScissor: outside a render pass");
    requireThat(
        rect.x >= 0 && rect.y >= 0 && rect.width >= 0 && rect.height >= 0 && rect.x + rect.width <= m_width
            && rect.y + rect.height <= m_height,
        "setScissor: outside the target"
    );
    m_device.recorded.push_back({.kind = CommandKind::SetScissor, .scissor = rect});
}

void RecordingCommandList::beginGpuZone(std::string_view name)
{
    m_device.gpuZones.emplace_back(name);
}

void RecordingCommandList::endGpuZone()
{
}

void RecordingCommandList::recordBindPipeline(const rhi::Pipeline& pipeline)
{
    requireThat(m_inPass, "bindPipeline: outside a render pass");
    rhi::checkPipelineTarget(pipeline.desc(), m_target);
    m_pipeline = &pipeline;
    // Ресурсы задаются заново после каждой смены конвейера.
    m_bound.clear();
    m_hasVertexBuffer = false;
    m_hasIndexBuffer = false;
    m_hasInstanceBuffer = false;
    m_hasSecondVertexBuffer = false;
    m_device.recorded.push_back({.kind = CommandKind::BindPipeline, .shader = pipeline.desc().shader->desc().name});
}

void RecordingCommandList::setVertexBuffer(const rhi::Buffer& buffer, std::size_t /*offset*/)
{
    requireThat(buffer.desc().usage == rhi::BufferUsage::Vertex, "setVertexBuffer: not a vertex buffer");
    m_hasVertexBuffer = true;
    m_device.recorded.push_back({CommandKind::SetVertexBuffer});
}

void RecordingCommandList::setIndexBuffer(const rhi::Buffer& buffer)
{
    requireThat(buffer.desc().usage == rhi::BufferUsage::Index, "setIndexBuffer: not an index buffer");
    m_hasIndexBuffer = true;
    m_device.recorded.push_back({CommandKind::SetIndexBuffer});
}

void RecordingCommandList::setUniformBuffer(
    std::uint32_t set,
    std::uint32_t slot,
    const rhi::Buffer& buffer,
    std::size_t offset,
    std::size_t size
)
{
    binding(set, slot, rhi::BindingKind::UniformBlock);
    requireThat(buffer.desc().usage == rhi::BufferUsage::Uniform, "setUniformBuffer: not a uniform buffer");
    requireThat(offset % m_device.limits().uniformOffsetAlignment == 0, "setUniformBuffer: unaligned offset");
    requireThat(offset + size <= buffer.desc().size, "setUniformBuffer: past the end of the buffer");
    m_bound.emplace(set, slot);
    m_device.recorded.push_back({CommandKind::SetUniformBuffer, offset});
}

void RecordingCommandList::setTexture(
    std::uint32_t set,
    std::uint32_t slot,
    const rhi::Texture& texture,
    const rhi::Sampler& sampler
)
{
    const rhi::ShaderBinding& entry = binding(set, slot, rhi::BindingKind::Texture);
    requireThat(hasUsage(texture.desc(), rhi::kSampled), "setTexture: the texture is not for sampling");
    const bool shadow = entry.dimension == rhi::TextureDimension::Shadow2D;
    requireThat(
        sampler.desc().compare == shadow,
        "setTexture: a shadow texture needs a comparison sampler and only it"
    );
    requireThat(
        !shadow || rhi::isDepthFormat(texture.desc().format),
        "setTexture: a shadow texture is not a depth texture"
    );
    requireThat(
        texture.desc().cube == (entry.dimension == rhi::TextureDimension::Cube)
            && texture.desc().volume == (entry.dimension == rhi::TextureDimension::Texture3D)
            && texture.desc().array == (entry.dimension == rhi::TextureDimension::Texture2DArray),
        "setTexture: the texture is not of the shader's dimension"
    );
    requireThat(texture.state() == rhi::ResourceState::ShaderRead, "setTexture: the texture is not in ShaderRead");
    m_bound.emplace(set, slot);
    m_device.recorded.push_back({CommandKind::SetTexture});
}

void RecordingCommandList::generateMipmaps(rhi::Texture& texture)
{
    requireThat(!m_inPass, "generateMipmaps: inside a render pass");
    requireThat(texture.desc().mipmaps, "generateMipmaps: the texture has no mipmaps");
    m_device.recorded.push_back({CommandKind::GenerateMipmaps});
}

void RecordingCommandList::recordDraw(std::uint32_t vertexCount, std::uint32_t)
{
    checkDrawable();
    m_device.recorded.push_back({CommandKind::Draw, vertexCount});
}

void RecordingCommandList::recordDrawIndexed(std::uint32_t indexCount, std::uint32_t)
{
    checkDrawable();
    requireThat(m_hasIndexBuffer, "drawIndexed: no index buffer");
    m_device.recorded.push_back({CommandKind::DrawIndexed, indexCount});
}

void RecordingCommandList::setInstanceBuffer(const rhi::Buffer& buffer, std::size_t /*offset*/)
{
    requireThat(buffer.desc().usage == rhi::BufferUsage::Vertex, "setInstanceBuffer: not a vertex buffer");
    m_hasInstanceBuffer = true;
    m_device.recorded.push_back({CommandKind::SetInstanceBuffer});
}

void RecordingCommandList::setSecondVertexBuffer(const rhi::Buffer& buffer, std::size_t /*offset*/)
{
    requireThat(buffer.desc().usage == rhi::BufferUsage::Vertex, "setSecondVertexBuffer: not a vertex buffer");
    m_hasSecondVertexBuffer = true;
    m_device.recorded.push_back({CommandKind::SetSecondVertexBuffer});
}

void RecordingCommandList::recordDrawInstanced(std::uint32_t vertexCount, std::uint32_t instanceCount, std::uint32_t)
{
    checkDrawable();
    m_device.recorded.push_back({.kind = CommandKind::DrawInstanced, .value = vertexCount, .instances = instanceCount});
}

void RecordingCommandList::recordDrawIndexedInstanced(
    std::uint32_t indexCount,
    std::uint32_t instanceCount,
    std::uint32_t
)
{
    checkDrawable();
    requireThat(m_hasIndexBuffer, "drawIndexedInstanced: no index buffer");
    m_device.recorded.push_back(
        {.kind = CommandKind::DrawIndexedInstanced, .value = indexCount, .instances = instanceCount}
    );
}

void RecordingCommandList::recordTransition(rhi::Texture&, rhi::ResourceState, rhi::ResourceState to)
{
    requireThat(!m_inPass, "transition: inside a render pass");
    m_device.recorded.push_back({CommandKind::Transition, static_cast<std::uint64_t>(to)});
}

const rhi::ShaderBinding& RecordingCommandList::binding(
    std::uint32_t set,
    std::uint32_t slot,
    rhi::BindingKind kind
) const
{
    requireThat(m_pipeline != nullptr, "No pipeline is bound");
    const rhi::ShaderBinding* found = m_pipeline->desc().shader->findBinding({set, slot});
    requireThat(found != nullptr, "The shader has no resource at this set and binding");
    requireThat(found->kind == kind, "The shader resource is of another kind");

    return *found;
}

void RecordingCommandList::checkDrawable() const
{
    requireThat(m_inPass && m_pipeline != nullptr, "draw: no pipeline is bound");
    for (const rhi::ShaderBinding& entry : m_pipeline->desc().shader->desc().reflection.bindings) {
        requireThat(m_bound.contains({entry.slot.set, entry.slot.binding}), "draw: a shader resource is not set");
    }
    requireThat(m_pipeline->desc().vertexLayout.attributes.empty() || m_hasVertexBuffer, "draw: no vertex buffer");
    requireThat(
        m_pipeline->desc().instanceLayout.attributes.empty() || m_hasInstanceBuffer,
        "draw: no instance buffer"
    );
    requireThat(
        m_pipeline->desc().secondVertexLayout.attributes.empty() || m_hasSecondVertexBuffer,
        "draw: no second vertex buffer"
    );
}

RecordingDevice::RecordingDevice()
    : m_backBuffer({
          .width = kBackBufferSize,
          .height = kBackBufferSize,
          .format = rhi::kBackBufferColorFormat,
          .usage = rhi::kColorTarget,
      })
    , m_backBufferDepth({
          .width = kBackBufferSize,
          .height = kBackBufferSize,
          .format = rhi::kBackBufferDepthFormat,
          .usage = rhi::kDepthTarget,
      })
    , m_commands(*this)
{
    m_commands.transition(m_backBuffer, rhi::ResourceState::Present);
    recorded.clear();
}

std::unique_ptr<rhi::Buffer> RecordingDevice::createBuffer(const rhi::BufferDesc& desc, std::span<const std::byte> data)
{
    return std::make_unique<RecordingBuffer>(desc, data);
}

std::unique_ptr<rhi::Texture> RecordingDevice::createTexture(
    const rhi::TextureDesc& desc,
    std::span<const std::byte> pixels
)
{
    requireThat(desc.format != rhi::Format::None, "createTexture: no format");
    requireThat(pixels.empty() || hasUsage(desc, rhi::kSampled), "createTexture: pixels for a texture not sampled");
    createdTextures.push_back(desc);

    return std::make_unique<RecordingTexture>(desc);
}

void RecordingDevice::writeTexture(
    rhi::Texture& texture,
    const rhi::TextureRegion& region,
    std::span<const std::byte> pixels
)
{
    const rhi::TextureDesc& desc = texture.desc();
    requireThat(hasUsage(desc, rhi::kSampled), "writeTexture: the texture is not sampled");
    requireThat(!rhi::isBlockFormat(desc.format) && !desc.cube && !desc.volume, "writeTexture: not a flat texture");
    requireThat(rhi::regionInside(desc, region), "writeTexture: the region is outside the texture");
    requireThat(
        pixels.size() >= rhi::levelByteSize(desc.format, region.width, region.height),
        "writeTexture: fewer pixels than the region"
    );
    writtenRegions.push_back(region);
}

std::unique_ptr<rhi::Sampler> RecordingDevice::createSampler(const rhi::SamplerDesc& desc)
{
    return std::make_unique<rhi::Sampler>(desc);
}

std::unique_ptr<rhi::Shader> RecordingDevice::createShader(rhi::ShaderDesc desc)
{
    return std::make_unique<rhi::Shader>(std::move(desc));
}

std::unique_ptr<rhi::Pipeline> RecordingDevice::createPipeline(rhi::PipelineDesc desc)
{
    requireThat(desc.shader != nullptr, "createPipeline: no shader");
    requireThat(
        desc.colorFormat != rhi::Format::None || desc.depthFormat != rhi::Format::None,
        "createPipeline: neither colour nor depth"
    );
    requireThat(!rhi::isDepthFormat(desc.colorFormat), "createPipeline: colour has a depth format");
    requireThat(
        desc.depthFormat == rhi::Format::None || rhi::isDepthFormat(desc.depthFormat),
        "createPipeline: depth has a colour format"
    );

    return std::make_unique<rhi::Pipeline>(std::move(desc));
}

void RecordingDevice::resizeBackBuffer(int width, int height)
{
    m_backBuffer.resize(width, height);
    m_backBufferDepth.resize(width, height);
}

std::vector<std::byte> RecordingDevice::readPixels(rhi::Texture& texture)
{
    const rhi::TextureDesc& desc = texture.desc();
    requireThat(hasUsage(desc, rhi::kColorTarget), "readPixels: the texture is not a colour target");
    requireThat(!m_commands.inPass(), "readPixels: inside a render pass");
    const std::size_t pixelSize = rhi::formatUnitBytes(desc.format);

    return std::vector<std::byte>(static_cast<std::size_t>(desc.width * desc.height) * pixelSize);
}

void RecordingDevice::present()
{
    requireThat(!m_commands.inPass(), "present: a render pass is open");
    requireThat(m_backBuffer.state() == rhi::ResourceState::Present, "present: the back buffer is not in Present");
    recorded.push_back({CommandKind::Present});
}

std::vector<CommandKind> RecordingDevice::kinds() const
{
    std::vector<CommandKind> result;
    result.reserve(recorded.size());
    for (const Command& command : recorded) {
        result.push_back(command.kind);
    }

    return result;
}

} // namespace yqlora::test
