#include "yqlora/editor/DecalEditing.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/Picking.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/render/Decal.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora::editor {

std::unique_ptr<Node3D> makeDecalNode()
{
    auto node = std::make_unique<Node3D>();
    node->setName(std::string(Decal::staticTypeName()));
    node->addComponent<Decal>().material = {builtin::kDefaultDecalMaterial};

    return node;
}

Node3D* createDecal(EditorSession& session, const SnapSettings& snap)
{
    Scene& scene = session.scene();
    scene.updateTransforms();
    std::unique_ptr<Node3D> node = makeDecalNode();
    Vec3 point = dropPoint(scene, session.viewRay(), snap);
    Vec3 normal = math::kWorldUp;
    if (const std::optional<SurfaceHit> hit = raycastSurfaces(scene, session.viewRay())) {
        point = hit->point;
        normal = hit->normal;
    }
    // Декаль проецирует вдоль своей -Z: внутрь поверхности.
    const Quat facing = lookRotation(-normal).value_or(Quat(1.0f, 0.0f, 0.0f, 0.0f));
    if (const auto* parent = dynamic_cast<const Node3D*>(scene.root())) {
        node->transform().setPosition(parent->toLocal(point));
        node->transform().setRotation(glm::inverse(poseOf(parent->worldMatrix()).rotation) * facing);
    } else {
        node->transform().setPosition(point);
        node->transform().setRotation(facing);
    }

    return dynamic_cast<Node3D*>(session.editing().addBranch(std::move(node), nullptr));
}

} // namespace yqlora::editor
