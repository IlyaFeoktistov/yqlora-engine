#include "yqlora/editor/ModelExport.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/import/GltfWriter.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/resource/BuiltinResourceTable.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <set>
#include <string>
#include <vector>

namespace yqlora::editor {

namespace {

constexpr std::string_view kModelExtension = ".gltf";
// Поле базового цвета у встроенных шейдеров (Standard, Blockout).
constexpr std::string_view kBaseColorField = "baseColor";

// Имя материала для файла: встроенного - из таблицы, из проекта - имя файла.
std::string materialName(const EditorSession& session, ResourceId id)
{
    if (const BuiltinResourceEntry* builtin = findBuiltinResource(id)) {
        return std::string(builtin->name);
    }
    const auto& project = session.project();
    const auto path = project ? project->resources().path(id) : std::nullopt;

    return path ? toUtf8(path->stem()) : std::string("Material");
}

GltfWriteMaterial writeMaterial(EditorSession& session, ResourceId id)
{
    const ResourceId used = id != 0 ? id : builtin::kDefaultMaterial;
    GltfWriteMaterial material{.name = materialName(session, used)};
    if (const MaterialData* data = session.resources().find<MaterialData>(used)) {
        const auto value = data->values.find(std::string(kBaseColorField));
        // Цвета материалов в файлах - sRGB, в glTF - линейные.
        if (value != data->values.end() && value->second.size() >= 3) {
            const std::vector<float>& c = value->second;
            material.baseColor = math::srgbToLinear(Vec4(c[0], c[1], c[2], c.size() > 3 ? c[3] : 1.0f));
        }
    }

    return material;
}

// Узлы с рендерером из выбранных и их потомков, каждый один раз.
void collect(const Node& node, std::set<const Node*>& seen, std::vector<const Node3D*>& result)
{
    if (!seen.insert(&node).second) {
        return;
    }
    const auto* spatial = dynamic_cast<const Node3D*>(&node);
    if (spatial && node.getComponent<MeshRenderer>()) {
        result.push_back(spatial);
    }
    for (const auto& child : node.children()) {
        collect(*child, seen, result);
    }
}

} // namespace

std::optional<std::filesystem::path> saveAsModel(
    EditorSession& session,
    std::span<const NodeId> nodes,
    const std::filesystem::path& folder,
    std::string_view name
)
{
    const auto& project = session.project();
    if (!project || name.empty()) {
        return std::nullopt;
    }
    const std::filesystem::path relative = folder / fromUtf8(std::string(name) + std::string(kModelExtension));
    const std::filesystem::path file = project->directory() / relative;
    if (std::filesystem::exists(file)) {
        return std::nullopt;
    }
    Scene& scene = session.scene();
    scene.updateTransforms();
    std::set<const Node*> seen;
    std::vector<const Node3D*> found;
    for (const NodeId id : nodes) {
        if (const Node* node = scene.find(id)) {
            collect(*node, seen, found);
        }
    }
    // Материалы живут, пока пишется файл: узлы ссылаются на них.
    std::vector<std::vector<GltfWriteMaterial>> materials(found.size());
    std::vector<GltfWriteNode> written;
    for (std::size_t i = 0; i < found.size(); ++i) {
        const auto& renderer = *found[i]->getComponent<MeshRenderer>();
        const MeshData* mesh = session.resources().find<MeshData>(renderer.drawnMesh().id);
        if (!mesh) {
            continue;
        }
        for (std::size_t slot = 0; slot < std::max<std::size_t>(mesh->submeshes.size(), 1); ++slot) {
            materials[i].push_back(writeMaterial(session, renderer.material(slot).id));
        }
        const Mat4& world = found[i]->worldMatrix();
        const Pose pose = poseOf(world);
        written.push_back({
            .name = found[i]->name(),
            .mesh = mesh,
            .position = pose.position,
            .rotation = pose.rotation,
            .scale = axisScaleOf(world),
            .materials = materials[i],
        });
    }
    if (written.empty()) {
        return std::nullopt;
    }
    std::filesystem::create_directories(file.parent_path());
    if (!writeGltf(file, written)) {
        return std::nullopt;
    }
    session.refreshResources();

    return relative;
}

} // namespace yqlora::editor
