#include "yqlora/editor/RopeBuilder.hpp"

#include "yqlora/editor/ChainBuilder.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/Rope.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace yqlora::editor {

std::unique_ptr<Node> buildRope(const RopeSettings& settings, const RopeAnchors& anchors)
{
    const Vec3 span = settings.end - settings.start;
    const float distance = glm::length(span);
    const std::optional<Quat> facing = lookRotation(span);
    if (distance < kMinRopeSize || !facing) {
        return nullptr;
    }
    auto root = std::make_unique<Node3D>(settings.name);
    root->transform().setPosition(settings.start);
    root->transform().setRotation(*facing);
    root->addComponent<MeshRenderer>();
    auto& rope = root->addComponent<Rope>();
    const float length = distance * (1.0f + std::max(settings.slack, 0.0f));
    rope.setLength(length);
    rope.setRadius(settings.radius);
    rope.setSegments(static_cast<int>(std::ceil(length / std::max(settings.segmentLength, kMinRopeSize))));
    rope.setPinStart(settings.attachStart);
    rope.setStartNode(NodeRef{anchors.start});
    rope.setPinEnd(settings.attachEnd);
    // Узел смотрит вдоль -Z: конец - на расстоянии по взгляду.
    rope.setEndPosition({0.0f, 0.0f, -distance});
    rope.setEndNode(NodeRef{anchors.end});

    return root;
}

Node* createRope(EditorSession& session, const RopeSettings& settings)
{
    Scene& scene = session.scene();
    scene.updateTransforms();
    const RopeAnchors anchors{
        .start = settings.attachStart ? bodyNodeAt(scene, settings.start) : 0,
        .end = settings.attachEnd ? bodyNodeAt(scene, settings.end) : 0,
    };
    std::unique_ptr<Node> rope = buildRope(settings, anchors);
    if (!rope) {
        return nullptr;
    }
    if (const auto* parent = dynamic_cast<const Node3D*>(scene.root())) {
        static_cast<Node3D&>(*rope).transform().setPosition(parent->toLocal(settings.start));
    }

    return session.editing().addBranch(std::move(rope), nullptr);
}

} // namespace yqlora::editor
