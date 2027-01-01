#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/BufferRing.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/GpuResourceCache.hpp"
#include "yqlora/rhi/Device.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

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
    // Индексов всех уровней детализации подряд (drawnIndices).
    std::uint32_t indexCount = 0;
    // Отпечаток индексов: ревизия с теми же индексами и числом вершин
    // переписывает только вершины.
    std::uint64_t indexHash = 0;
    // Меш, который уже менялся (меш из кода: ткань, блокаут), рисуется из
    // динамических буферов вершин по кругу: vertices и запасные. Новая
    // ревизия пишется в запасной, которым дольше всех не рисовали, и он
    // становится vertices. Пусто - вершины неподвижные.
    std::vector<std::unique_ptr<rhi::Buffer>> spareVertices;
    // Кадр последней записи вершин (GpuMeshCache::endFrame).
    std::uint64_t writtenFrame = 0;
};

YQLORA_API std::unique_ptr<GpuMesh> uploadMesh(rhi::Device& device, const MeshData& data);

// Буферы меша и все его индексы (у меша с уровнями детализации - все
// уровни); конвейер уже выбран.
YQLORA_API void drawMesh(rhi::CommandList& commands, const GpuMesh& mesh);

// Только диапазон индексов (подмеш).
YQLORA_API void drawMesh(
    rhi::CommandList& commands,
    const GpuMesh& mesh,
    std::uint32_t firstIndex,
    std::uint32_t indexCount
);

// Копии мешей кадра в видеопамяти и списков их экземпляров
// (DrawItem::instances), см. GpuResourceCache.
class YQLORA_API GpuMeshCache {
public:
    explicit GpuMeshCache(rhi::Device& device);

    const GpuMesh& get(const DrawItem& item);
    // Новая ревизия с теми же индексами и числом вершин переписывает
    // вершины на месте (см. GpuMesh::spareVertices), иначе копия - заново.
    const GpuMesh& get(ResourceId id, std::uint64_t revision, const MeshData& mesh);
    // Экземпляры элемента с непустым списком: грузятся, когда их ещё нет
    // или ревизия другая; список кадра (DrawItem::frameInstances) - один
    // раз за кадр в кольцо кадра.
    BufferSlice instances(const DrawItem& item);

    // Сколько раз списки экземпляров грузились в видеопамять (тесты).
    std::uint64_t instanceUploads() const
    {
        return m_instanceUploads;
    }

    // Сколько раз вершины переписывались на месте (тесты).
    std::uint64_t vertexRewrites() const
    {
        return m_vertexRewrites;
    }

    // Кадр показан (Device::present).
    void endFrame();

private:
    bool rewrite(GpuMesh& gpu, const MeshData& mesh);

    rhi::Device& m_device;
    GpuResourceCache<GpuMesh> m_meshes;
    GpuResourceCache<rhi::Buffer> m_instances;
    BufferRing m_frameRing;
    // Списки кадра, уже лежащие в кольце: по адресу списка, с самим списком,
    // чтобы адрес не освободился до конца кадра.
    std::unordered_map<const void*, std::pair<std::shared_ptr<const std::vector<MeshInstance>>, BufferSlice>>
        m_frameLists;
    std::uint64_t m_instanceUploads = 0;
    std::uint64_t m_vertexRewrites = 0;
    std::uint64_t m_frame = 0;
};

// Подмеш элемента кадра: один меш или все его экземпляры одним вызовом;
// конвейер уже выбран.
YQLORA_API void drawItem(rhi::CommandList& commands, GpuMeshCache& meshes, const DrawItem& item);

// Подмеш элемента count раз, экземплярами из buffer с offset байт
// (DrawBatch); конвейер вариантом экземпляров уже выбран.
YQLORA_API void drawItemInstances(
    rhi::CommandList& commands,
    GpuMeshCache& meshes,
    const DrawItem& item,
    const rhi::Buffer& buffer,
    std::size_t offset,
    std::uint32_t count
);

} // namespace yqlora
