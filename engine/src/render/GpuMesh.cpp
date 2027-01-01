#include "yqlora/render/GpuMesh.hpp"

#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/MeshData.hpp"

#define XXH_INLINE_ALL
#include <xxhash.h>

#include <algorithm>
#include <cstddef>
#include <span>

namespace yqlora {

rhi::VertexLayout skinVertexLayout()
{
    return {
        .stride = sizeof(VertexSkin),
        .attributes = {
            {kJointsLocation, rhi::VertexFormat::Float4, offsetof(VertexSkin, joints)},
            {kWeightsLocation, rhi::VertexFormat::Float4, offsetof(VertexSkin, weights)},
        },
    };
}

rhi::VertexLayout meshVertexLayout()
{
    return {
        .stride = sizeof(Vertex),
        .attributes = {
            {kPositionLocation, rhi::VertexFormat::Float3, offsetof(Vertex, position)},
            {kNormalLocation, rhi::VertexFormat::Float3, offsetof(Vertex, normal)},
            {kUv0Location, rhi::VertexFormat::Float2, offsetof(Vertex, uv0)},
            {kTangentLocation, rhi::VertexFormat::Float4, offsetof(Vertex, tangent)},
        },
    };
}

namespace {

// Отпечаток индексов всех уровней подряд, как их получает видеокарта, без
// сборки общего списка.
std::uint64_t indexHashOf(const MeshData& data)
{
    XXH3_state_t* state = XXH3_createState();
    XXH3_64bits_reset(state);
    XXH3_64bits_update(state, data.indices.data(), data.indices.size() * sizeof(std::uint32_t));
    for (const MeshLod& lod : data.lods) {
        XXH3_64bits_update(state, lod.indices.data(), lod.indices.size() * sizeof(std::uint32_t));
    }
    const std::uint64_t hash = XXH3_64bits_digest(state);
    XXH3_freeState(state);

    return hash;
}

} // namespace

std::unique_ptr<GpuMesh> uploadMesh(rhi::Device& device, const MeshData& data)
{
    const std::span<const std::byte> vertices = std::as_bytes(std::span(data.vertices));
    const std::vector<std::uint32_t> drawn = drawnIndices(data);
    const std::span<const std::byte> indices = std::as_bytes(std::span(drawn));

    auto mesh = std::make_unique<GpuMesh>();
    mesh->vertices = device.createBuffer({.size = vertices.size(), .usage = rhi::BufferUsage::Vertex}, vertices);
    mesh->indices = device.createBuffer({.size = indices.size(), .usage = rhi::BufferUsage::Index}, indices);
    mesh->indexCount = static_cast<std::uint32_t>(drawn.size());
    mesh->indexHash = indexHashOf(data);
    if (!data.skin.empty()) {
        const std::span<const std::byte> skin = std::as_bytes(std::span(data.skin));
        mesh->skin = device.createBuffer({.size = skin.size(), .usage = rhi::BufferUsage::Vertex}, skin);
    }

    return mesh;
}

void drawMesh(rhi::CommandList& commands, const GpuMesh& mesh)
{
    drawMesh(commands, mesh, 0, mesh.indexCount);
}

void drawMesh(rhi::CommandList& commands, const GpuMesh& mesh, std::uint32_t firstIndex, std::uint32_t indexCount)
{
    if (indexCount == 0 || firstIndex + indexCount > mesh.indexCount) {
        return;
    }
    commands.setVertexBuffer(*mesh.vertices);
    if (mesh.skin) {
        commands.setSecondVertexBuffer(*mesh.skin);
    }
    commands.setIndexBuffer(*mesh.indices);
    commands.drawIndexed(indexCount, firstIndex);
}

const GpuMesh& GpuMeshCache::get(const DrawItem& item)
{
    // Старую копию можно отдать сразу, даже если ею уже рисовали в этом
    // кадре: освобождение ждёт конца кадров (см. rhi::Device).
    return get(item.meshId, item.meshRevision, *item.mesh);
}

const GpuMesh& GpuMeshCache::get(ResourceId id, std::uint64_t revision, const MeshData& mesh)
{
    return m_meshes.get(
        id,
        revision,
        [&] {
            auto gpu = uploadMesh(m_device, mesh);
            gpu->writtenFrame = m_frame;

            return gpu;
        },
        [&](GpuMesh& gpu, std::uint64_t /*oldRevision*/) {
            return rewrite(gpu, mesh);
        }
    );
}

bool GpuMeshCache::rewrite(GpuMesh& gpu, const MeshData& mesh)
{
    const std::span<const std::byte> vertices = std::as_bytes(std::span(mesh.vertices));
    // Вторая запись за кадр попала бы в буфер, которым этот кадр уже
    // рисовал: тогда копия заново.
    const bool same = gpu.writtenFrame != m_frame && !gpu.skin && mesh.skin.empty()
                      && gpu.vertices->desc().size == vertices.size() && gpu.indexHash == indexHashOf(mesh);
    if (!same || vertices.empty()) {
        return false;
    }
    if (gpu.spareVertices.empty()) {
        // Первая смена: неподвижный буфер уходит, когда его дорисуют.
        const rhi::BufferDesc desc{.size = vertices.size(), .usage = rhi::BufferUsage::Vertex, .dynamic = true};
        gpu.vertices = m_device.createBuffer(desc);
        for (int i = 1; i < rhi::kFramesInFlight; ++i) {
            gpu.spareVertices.push_back(m_device.createBuffer(desc));
        }
    } else {
        // Запасной, которым дольше всех не рисовали, - спереди.
        std::swap(gpu.vertices, gpu.spareVertices.front());
        std::rotate(gpu.spareVertices.begin(), gpu.spareVertices.begin() + 1, gpu.spareVertices.end());
    }
    gpu.vertices->write(0, vertices);
    gpu.writtenFrame = m_frame;
    ++m_vertexRewrites;

    return true;
}

namespace {

// Начальная ёмкость кольца списков кадра: тысяча экземпляров; растёт само.
constexpr std::size_t kFrameInstancesCapacity = 1024 * sizeof(MeshInstance);

} // namespace

GpuMeshCache::GpuMeshCache(rhi::Device& device)
    : m_device(device)
    , m_frameRing(device, rhi::BufferUsage::Vertex, sizeof(MeshInstance), kFrameInstancesCapacity)
{
}

void GpuMeshCache::endFrame()
{
    ++m_frame;
    m_meshes.endFrame();
    m_instances.endFrame();
    m_frameLists.clear();
    m_frameRing.reset();
}

BufferSlice GpuMeshCache::instances(const DrawItem& item)
{
    if (item.frameInstances) {
        auto [found, added] = m_frameLists.try_emplace(item.frameInstances.get());
        if (added) {
            found->second = {
                item.frameInstances,
                m_frameRing.push(std::as_bytes(std::span(*item.frameInstances))),
            };
        }

        return found->second.second;
    }
    const rhi::Buffer& buffer = m_instances.get(item.instancesId, item.instancesRevision, [&] {
        ++m_instanceUploads;
        const std::span<const std::byte> bytes = std::as_bytes(std::span(*item.instances));

        return m_device.createBuffer({.size = bytes.size(), .usage = rhi::BufferUsage::Vertex}, bytes);
    });

    return {&buffer, 0, buffer.desc().size};
}

void drawItem(rhi::CommandList& commands, GpuMeshCache& meshes, const DrawItem& item)
{
    if (!item.instances) {
        drawMesh(commands, meshes.get(item), item.firstIndex, item.indexCount);

        return;
    }
    if (item.instances->empty()) {
        return;
    }
    const BufferSlice instances = meshes.instances(item);
    drawItemInstances(
        commands,
        meshes,
        item,
        *instances.buffer,
        instances.offset,
        static_cast<std::uint32_t>(item.instances->size())
    );
}

void drawItemInstances(
    rhi::CommandList& commands,
    GpuMeshCache& meshes,
    const DrawItem& item,
    const rhi::Buffer& buffer,
    std::size_t offset,
    std::uint32_t count
)
{
    const GpuMesh& mesh = meshes.get(item);
    if (count == 0 || item.indexCount == 0 || item.firstIndex + item.indexCount > mesh.indexCount) {
        return;
    }
    commands.setVertexBuffer(*mesh.vertices);
    commands.setIndexBuffer(*mesh.indices);
    commands.setInstanceBuffer(buffer, offset);
    commands.drawIndexedInstanced(item.indexCount, count, item.firstIndex);
}

} // namespace yqlora
