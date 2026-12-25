#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/GpuResourceCache.hpp"
#include "yqlora/rhi/Device.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <cstdint>
#include <memory>

namespace yqlora {

struct DrawItem;
struct MeshData;

// Раскладка Vertex по местам входов профиля шейдеров (ShaderProfile.hpp) для конвейеров, которые рисуют меши.
YQLORA_API rhi::VertexLayout meshVertexLayout();
// Второй поток вершин меша со скином: VertexSkin.
YQLORA_API rhi::VertexLayout skinVertexLayout();

// Меш в видеопамяти.
struct GpuMesh {
    std::unique_ptr<rhi::Buffer> vertices;
    std::unique_ptr<rhi::Buffer> indices;
    // Поток костей меша со скином (MeshData::skin); nullptr у неподвижного.
    std::unique_ptr<rhi::Buffer> skin;
    std::uint32_t indexCount = 0;
};

YQLORA_API std::unique_ptr<GpuMesh> uploadMesh(rhi::Device& device, const MeshData& data);

// Буферы меша и все его треугольники; конвейер уже выбран.
YQLORA_API void drawMesh(rhi::CommandList& commands, const GpuMesh& mesh);

// Только диапазон индексов (подмеш).
YQLORA_API void drawMesh(
    rhi::CommandList& commands,
    const GpuMesh& mesh,
    std::uint32_t firstIndex,
    std::uint32_t indexCount
);

// Копии мешей кадра в видеопамяти, см. GpuResourceCache.
class YQLORA_API GpuMeshCache {
public:
    explicit GpuMeshCache(rhi::Device& device)
        : m_device(device)
    {
    }

    const GpuMesh& get(const DrawItem& item);
    const GpuMesh& get(ResourceId id, std::uint64_t revision, const MeshData& mesh);

    void endFrame()
    {
        m_meshes.endFrame();
    }

private:
    rhi::Device& m_device;
    GpuResourceCache<GpuMesh> m_meshes;
};

} // namespace yqlora
