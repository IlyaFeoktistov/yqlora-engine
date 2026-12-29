#include "yqlora/render/MeshData.hpp"

#include <glm/common.hpp>

namespace yqlora {

Bounds computeBounds(const std::vector<Vertex>& vertices)
{
    if (vertices.empty()) {
        return {};
    }
    Bounds bounds{vertices.front().position, vertices.front().position};
    for (const Vertex& vertex : vertices) {
        bounds.min = glm::min(bounds.min, vertex.position);
        bounds.max = glm::max(bounds.max, vertex.position);
    }

    return bounds;
}

std::vector<std::uint32_t> drawnIndices(const MeshData& mesh)
{
    std::vector<std::uint32_t> indices = mesh.indices;
    for (const MeshLod& lod : mesh.lods) {
        indices.insert(indices.end(), lod.indices.begin(), lod.indices.end());
    }

    return indices;
}

IndexRange levelRange(const MeshData& mesh, std::size_t level, std::size_t slot)
{
    if (level == 0) {
        return slot < mesh.submeshes.size()
                   ? IndexRange{mesh.submeshes[slot].firstIndex, mesh.submeshes[slot].indexCount}
                   : IndexRange{};
    }
    if (level > mesh.lods.size()) {
        return {};
    }
    auto offset = static_cast<std::uint32_t>(mesh.indices.size());
    for (std::size_t i = 0; i + 1 < level; ++i) {
        offset += static_cast<std::uint32_t>(mesh.lods[i].indices.size());
    }
    const MeshLod& lod = mesh.lods[level - 1];
    if (slot >= lod.submeshes.size()) {
        return {};
    }

    return {offset + lod.submeshes[slot].firstIndex, lod.submeshes[slot].indexCount};
}

void finishSingleMaterial(MeshData& mesh)
{
    SubMesh all;
    all.indexCount = static_cast<std::uint32_t>(mesh.indices.size());
    mesh.submeshes = {all};
    mesh.bounds = computeBounds(mesh.vertices);
}

} // namespace yqlora
