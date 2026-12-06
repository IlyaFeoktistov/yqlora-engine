#include "yqlora/editor/BlockoutCreation.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/physics/MeshCollider.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <memory>
#include <string>

namespace yqlora::editor {

namespace {

// Стена из меню: 4 м вдоль X (высота и толщина - по умолчанию у фигуры).
constexpr float kNewWallHalfLength = 2.0f;

} // namespace

Node* createBlockoutShape(EditorSession& session, BlockoutKind kind, const SnapSettings& snap)
{
    Scene& scene = session.scene();
    scene.updateTransforms();
    auto node = std::make_unique<Node3D>();
    node->setName(std::string(enumName(kind)));
    auto& renderer = node->addComponent<MeshRenderer>();
    renderer.setMaterials({{builtin::kBlockoutGreyMaterial}});
    auto& shape = node->addComponent<BlockoutShape>();
    shape.setKind(kind);
    if (kind == BlockoutKind::Wall) {
        shape.setPoints({{-kNewWallHalfLength, 0.0f}, {kNewWallHalfLength, 0.0f}});
    }
    node->addComponent<MeshCollider>().setSource(MeshSource::Renderer);
    const Vec3 point = dropPoint(scene, session.viewRay(), snap);
    if (const auto* parent = dynamic_cast<const Node3D*>(scene.root())) {
        node->transform().setPosition(parent->toLocal(point));
    } else {
        node->transform().setPosition(point);
    }

    return session.editing().addBranch(std::move(node), nullptr);
}

} // namespace yqlora::editor
