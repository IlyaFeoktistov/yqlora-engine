#include "yqlora/audio/AcousticScene.hpp"

#include "yqlora/audio/AcousticMaterial.hpp"
#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/physics/PhysicsQuery.hpp"

#include <phonon.h>

#include <algorithm>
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

AcousticSceneData buildAcousticScene(const Acoustics& acoustics, const TriangleSource& collect)
{
    std::vector<IPLVector3> vertices;
    std::vector<IPLTriangle> triangles;
    std::vector<IPLint32> materialIndices;
    std::vector<IPLMaterial> materials;
    std::map<MaterialKey, IPLint32> known;
    collect([&](const StaticTriangle& triangle) {
        const AcousticMaterial acoustic = triangle.material ? acousticMaterialOf(*triangle.material)
                                                            : acousticMaterialOf(PhysicsMaterialData{});
        const MaterialKey key{acoustic.absorption, acoustic.scattering, acoustic.transmission};
        auto [found, added] = known.try_emplace(key, static_cast<IPLint32>(materials.size()));
        if (added) {
            IPLMaterial material{};
            std::copy(acoustic.absorption.begin(), acoustic.absorption.end(), material.absorption);
            material.scattering = acoustic.scattering;
            std::copy(acoustic.transmission.begin(), acoustic.transmission.end(), material.transmission);
            materials.push_back(material);
        }
        const auto base = static_cast<IPLint32>(vertices.size());
        for (const Vec3& corner : triangle.vertices) {
            vertices.push_back(toIpl(corner));
        }
        triangles.push_back({{base, base + 1, base + 2}});
        materialIndices.push_back(found->second);
    });

    AcousticSceneData data;
    IPLSceneSettings settings{};
    settings.type = static_cast<IPLSceneType>(acousticSceneType(acoustics));
    settings.embreeDevice = acoustics.embree();
    if (iplSceneCreate(acoustics.context(), &settings, &data.scene) != IPL_STATUS_SUCCESS) {
        data.scene = nullptr;

        return data;
    }
    if (!triangles.empty()) {
        IPLStaticMeshSettings mesh{};
        mesh.numVertices = static_cast<IPLint32>(vertices.size());
        mesh.numTriangles = static_cast<IPLint32>(triangles.size());
        mesh.numMaterials = static_cast<IPLint32>(materials.size());
        mesh.vertices = vertices.data();
        mesh.triangles = triangles.data();
        mesh.materialIndices = materialIndices.data();
        mesh.materials = materials.data();
        if (iplStaticMeshCreate(data.scene, &mesh, &data.mesh) == IPL_STATUS_SUCCESS) {
            iplStaticMeshAdd(data.mesh, data.scene);
        } else {
            data.mesh = nullptr;
            log::warn("Steam Audio: the world geometry is not taken, there is no reverb from it");
        }
    }
    iplSceneCommit(data.scene);

    return data;
}

} // namespace yqlora
