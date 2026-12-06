#include "yqlora/render/RuntimeMeshes.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <utility>

namespace yqlora {

ResourceRef addRuntimeMesh(const EngineServices& services, MeshData mesh)
{
    return {services.resources().addRuntime(std::move(mesh))};
}

bool updateRuntimeMesh(const EngineServices& services, ResourceRef mesh, MeshData data)
{
    return services.resources().updateRuntime(mesh.id, std::move(data));
}

bool removeRuntimeMesh(const EngineServices& services, ResourceRef mesh)
{
    return services.resources().removeRuntime(mesh.id);
}

} // namespace yqlora
