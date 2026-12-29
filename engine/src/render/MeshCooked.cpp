#include "yqlora/render/MeshData.hpp"
#include "yqlora/resource/CookedFormat.hpp"

namespace yqlora {

namespace {

constexpr std::uint32_t kMeshVersion = 3;
// Подмеш без материала исходного файла.
constexpr std::int32_t kNoSourceMaterial = -1;

void writeMesh(const MeshData& mesh, ByteWriter& out)
{
    out.writeArray(std::span<const Vertex>(mesh.vertices));
    out.writeArray(std::span<const VertexSkin>(mesh.skin));
    out.writeArray(std::span<const std::uint32_t>(mesh.indices));
    out.writeSize(mesh.submeshes.size());
    for (const SubMesh& submesh : mesh.submeshes) {
        out.write(submesh.firstIndex);
        out.write(submesh.indexCount);
        out.write(static_cast<std::int32_t>(submesh.sourceMaterial.value_or(kNoSourceMaterial)));
        out.writeString(submesh.sourceMaterialName);
    }
    out.write(mesh.bounds);
    out.writeSize(mesh.lods.size());
    for (const MeshLod& lod : mesh.lods) {
        out.writeArray(std::span<const std::uint32_t>(lod.indices));
        out.writeArray(std::span<const IndexRange>(lod.submeshes));
        out.write(lod.screenSize);
    }
}

void readMesh(ByteReader& in, MeshData& mesh)
{
    mesh.vertices = in.readArray<Vertex>();
    mesh.skin = in.readArray<VertexSkin>();
    mesh.indices = in.readArray<std::uint32_t>();
    mesh.submeshes.resize(in.readSize());
    for (SubMesh& submesh : mesh.submeshes) {
        submesh.firstIndex = in.read<std::uint32_t>();
        submesh.indexCount = in.read<std::uint32_t>();
        if (const auto material = in.read<std::int32_t>(); material != kNoSourceMaterial) {
            submesh.sourceMaterial = material;
        }
        submesh.sourceMaterialName = in.readString();
    }
    mesh.bounds = in.read<Bounds>();
    mesh.lods.resize(in.readSize());
    for (MeshLod& lod : mesh.lods) {
        lod.indices = in.readArray<std::uint32_t>();
        lod.submeshes = in.readArray<IndexRange>();
        lod.screenSize = in.read<float>();
    }
}

} // namespace

CookedFormat meshCookedFormat()
{
    return cookedFormat<MeshData, writeMesh, readMesh>(kMeshVersion);
}

} // namespace yqlora
