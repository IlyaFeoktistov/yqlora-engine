#include "yqlora/render/MeshData.hpp"
#include "yqlora/resource/CookedFormat.hpp"

namespace yqlora {

namespace {

constexpr std::uint32_t kMeshVersion = 2;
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
}

} // namespace

CookedFormat meshCookedFormat()
{
    return cookedFormat<MeshData, writeMesh, readMesh>(kMeshVersion);
}

} // namespace yqlora
