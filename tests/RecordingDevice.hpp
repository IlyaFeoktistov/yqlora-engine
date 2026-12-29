#pragma once

#include <yqlora/rhi/Device.hpp>

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

// rhi::Device без видеокарты: записывает команды и проверяет контракты RHI
// (порядок вызовов, состояния текстур, форматы конвейера и цели, привязки).
// Нарушение - std::logic_error, как и в настоящих бэкендах.
namespace yqlora::test {

enum class CommandKind {
    Transition,
    BeginPass,
    EndPass,
    SetViewport,
    SetScissor,
    BindPipeline,
    SetVertexBuffer,
    SetIndexBuffer,
    SetInstanceBuffer,
    SetSecondVertexBuffer,
    SetUniformBuffer,
    SetTexture,
    GenerateMipmaps,
    Draw,
    DrawIndexed,
    DrawInstanced,
    DrawIndexedInstanced,
    Present,
};

struct Command {
    CommandKind kind;
    // Число вершин или индексов у Draw, смещение у SetUniformBuffer, новое
    // состояние у Transition.
    std::uint64_t value = 0;
    // Прямоугольник у SetScissor.
    rhi::ScissorRect scissor{};
    // Шейдер конвейера у BindPipeline.
    std::string shader{};
    // Число экземпляров у инстансных вызовов.
    std::uint32_t instances = 0;
};

class RecordingBuffer final : public rhi::Buffer {
public:
    RecordingBuffer(const rhi::BufferDesc& desc, std::span<const std::byte> data);

    void write(std::size_t offset, std::span<const std::byte> data) override;

    std::vector<std::byte> bytes;
};

class RecordingTexture final : public rhi::Texture {
public:
    using rhi::Texture::Texture;

    void resize(int width, int height)
    {
        setSize(width, height);
    }
};

class RecordingDevice;

class RecordingCommandList final : public rhi::CommandList {
public:
    explicit RecordingCommandList(RecordingDevice& device)
        : m_device(device)
    {
    }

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

    bool inPass() const
    {
        return m_inPass;
    }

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
    void recordTransition(rhi::Texture& texture, rhi::ResourceState from, rhi::ResourceState to) override;

private:
    const rhi::ShaderBinding& binding(std::uint32_t set, std::uint32_t binding, rhi::BindingKind kind) const;
    void checkDrawable() const;

    RecordingDevice& m_device;
    bool m_inPass = false;
    rhi::TargetFormats m_target;
    // Размер целей открытого прохода: область вывода внутри него.
    int m_width = 0;
    int m_height = 0;
    const rhi::Pipeline* m_pipeline = nullptr;
    std::set<std::pair<std::uint32_t, std::uint32_t>> m_bound;
    bool m_hasVertexBuffer = false;
    bool m_hasInstanceBuffer = false;
    bool m_hasSecondVertexBuffer = false;
    bool m_hasIndexBuffer = false;
};

class RecordingDevice final : public rhi::Device {
public:
    static constexpr int kBackBufferSize = 64;

    RecordingDevice();

    const rhi::DeviceLimits& limits() const override
    {
        return m_limits;
    }

    // Что устройство умеет; по умолчанию - никаких сжатых форматов.
    void setLimits(const rhi::DeviceLimits& limits)
    {
        m_limits = limits;
    }

    std::unique_ptr<rhi::Buffer> createBuffer(const rhi::BufferDesc& desc, std::span<const std::byte> data) override;
    std::unique_ptr<rhi::Texture> createTexture(
        const rhi::TextureDesc& desc,
        std::span<const std::byte> pixels
    ) override;
    void writeTexture(
        rhi::Texture& texture,
        const rhi::TextureRegion& region,
        std::span<const std::byte> pixels
    ) override;
    std::unique_ptr<rhi::Sampler> createSampler(const rhi::SamplerDesc& desc) override;
    std::unique_ptr<rhi::Shader> createShader(rhi::ShaderDesc desc) override;
    std::unique_ptr<rhi::Pipeline> createPipeline(rhi::PipelineDesc desc) override;

    rhi::Texture& backBuffer() override
    {
        return m_backBuffer;
    }

    rhi::Texture& backBufferDepth() override
    {
        return m_backBufferDepth;
    }

    void resizeBackBuffer(int width, int height) override;

    rhi::CommandList& commands() override
    {
        return m_commands;
    }

    void present() override;

    // Видеокарты нет: картинка - нули нужного размера.
    std::vector<std::byte> readPixels(rhi::Texture& texture) override;

    bool setVsync(bool) override
    {
        return true;
    }

    // Видеокарты нет: замеров тоже.
    std::vector<rhi::GpuZoneTime> takeGpuZones() override
    {
        return {};
    }

    // Имена начатых зон времени видеокарты всех кадров.
    std::vector<std::string> gpuZones;
    // Записанные команды всех кадров.
    std::vector<Command> recorded;
    // Описания всех созданных текстур по порядку.
    std::vector<rhi::TextureDesc> createdTextures;
    std::vector<rhi::TextureRegion> writtenRegions;

    std::vector<CommandKind> kinds() const;

private:
    rhi::DeviceLimits m_limits;
    RecordingTexture m_backBuffer;
    RecordingTexture m_backBufferDepth;
    RecordingCommandList m_commands;
};

} // namespace yqlora::test
