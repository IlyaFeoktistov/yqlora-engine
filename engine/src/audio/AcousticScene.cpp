#include "yqlora/audio/AcousticScene.hpp"

#include "yqlora/audio/AcousticMaterial.hpp"
#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/physics/PhysicsQuery.hpp"

#include <phonon.h>

#include <algorithm>
#include <iterator>
#include <map>
#include <tuple>
#include <vector>

namespace yqlora {

namespace {

// Ключ материала сцены: одинаковые значения - один материал.
using MaterialKey = std::tuple<AcousticBands, float, AcousticBands>;

IPLVector3 toIpl(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

} // namespace

void AcousticSceneData::release()
{
    if (mesh) {
        // Сцена Embree держит добавленный меш, пока его не снимут и не
        // закоммитят сцену: иначе не отпускаются ни меш, ни сцена.
        if (scene) {
            iplStaticMeshRemove(mesh, scene);
            iplSceneCommit(scene);
        }
        iplStaticMeshRelease(&mesh);
    }
    if (scene) {
        iplSceneRelease(&scene);
    }
}

int acousticSceneType(const Acoustics& acoustics)
{
    return acoustics.embree() ? IPL_SCENETYPE_EMBREE : IPL_SCENETYPE_DEFAULT;
}

AcousticMesh collectAcousticMesh(const TriangleSource& collect)
{
    AcousticMesh mesh;
    std::map<MaterialKey, int> known;
    collect([&](const StaticTriangle& triangle) {
        const AcousticMaterial acoustic = triangle.material ? acousticMaterialOf(*triangle.material)
                                                            : acousticMaterialOf(PhysicsMaterialData{});
        const MaterialKey key{acoustic.absorption, acoustic.scattering, acoustic.transmission};
        const auto [found, added] = known.try_emplace(key, static_cast<int>(mesh.materials.size()));
        if (added) {
            mesh.materials.push_back(acoustic);
        }
        mesh.vertices.insert(mesh.vertices.end(), std::begin(triangle.vertices), std::end(triangle.vertices));
        mesh.materialIndices.push_back(found->second);
    });

    return mesh;
}

AcousticSceneData buildAcousticScene(const Acoustics& acoustics, const AcousticMesh& mesh)
{
    std::vector<IPLVector3> vertices;
    vertices.reserve(mesh.vertices.size());
    for (const Vec3& vertex : mesh.vertices) {
        vertices.push_back(toIpl(vertex));
    }
    std::vector<IPLTriangle> triangles;
    triangles.reserve(mesh.materialIndices.size());
    for (std::size_t i = 0; i < mesh.materialIndices.size(); ++i) {
        const auto base = static_cast<IPLint32>(i * 3);
        triangles.push_back({{base, base + 1, base + 2}});
    }
    std::vector<IPLint32> materialIndices(mesh.materialIndices.begin(), mesh.materialIndices.end());
    std::vector<IPLMaterial> materials;
    for (const AcousticMaterial& acoustic : mesh.materials) {
        IPLMaterial material{};
        std::copy(acoustic.absorption.begin(), acoustic.absorption.end(), material.absorption);
        material.scattering = acoustic.scattering;
        std::copy(acoustic.transmission.begin(), acoustic.transmission.end(), material.transmission);
        materials.push_back(material);
    }

    AcousticSceneData data;
    IPLSceneSettings settings{};
    settings.type = static_cast<IPLSceneType>(acousticSceneType(acoustics));
    settings.embreeDevice = acoustics.embree();
    if (iplSceneCreate(acoustics.context(), &settings, &data.scene) != IPL_STATUS_SUCCESS) {
        data.scene = nullptr;

        return data;
    }
    if (!triangles.empty()) {
        IPLStaticMeshSettings meshSettings{};
        meshSettings.numVertices = static_cast<IPLint32>(vertices.size());
        meshSettings.numTriangles = static_cast<IPLint32>(triangles.size());
        meshSettings.numMaterials = static_cast<IPLint32>(materials.size());
        meshSettings.vertices = vertices.data();
        meshSettings.triangles = triangles.data();
        meshSettings.materialIndices = materialIndices.data();
        meshSettings.materials = materials.data();
        if (iplStaticMeshCreate(data.scene, &meshSettings, &data.mesh) == IPL_STATUS_SUCCESS) {
            iplStaticMeshAdd(data.mesh, data.scene);
        } else {
            data.mesh = nullptr;
            log::warn("Steam Audio: the world geometry is not taken, there is no reverb from it");
        }
    }
    iplSceneCommit(data.scene);

    return data;
}

AcousticSceneData buildAcousticScene(const Acoustics& acoustics, const TriangleSource& collect)
{
    return buildAcousticScene(acoustics, collectAcousticMesh(collect));
}

} // namespace yqlora
