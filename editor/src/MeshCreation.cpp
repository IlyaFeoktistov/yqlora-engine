#include "yqlora/editor/MeshCreation.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/render/BuiltinMeshes.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <cctype>

namespace yqlora::editor {

namespace {

constexpr std::string_view kLabelPrefix = "builtinMesh.";

// "plane grid" -> "Plane Grid": имя узла.
std::string titleOf(std::string_view name)
{
    std::string title(name);
    bool start = true;
    for (char& c : title) {
        if (start) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        start = c == ' ';
    }

    return title;
}

} // namespace

std::string builtinMeshLabelKey(std::string_view meshName)
{
    std::string key(kLabelPrefix);
    for (const char c : meshName) {
        key += c == ' ' ? '_' : c;
    }

    return key;
}

Node* createBuiltinMesh(EditorSession& session, ResourceId mesh, const SnapSettings& snap)
{
    const auto meshes = builtinMeshes();
    const auto found = std::ranges::find(meshes, mesh, &BuiltinMesh::id);
    if (found == meshes.end()) {
        return nullptr;
    }
    Scene& scene = session.scene();
    scene.updateTransforms();
    auto node = std::make_unique<Node3D>();
    node->setName(titleOf(found->name));
    node->addComponent<MeshRenderer>().setMesh(ResourceRef{mesh});
    const Vec3 point = dropPoint(scene, session.viewRay(), snap);
    const auto* parent = dynamic_cast<const Node3D*>(scene.root());
    node->transform().setPosition(parent ? parent->toLocal(point) : point);

    return session.editing().addBranch(std::move(node), nullptr);
}

} // namespace yqlora::editor
