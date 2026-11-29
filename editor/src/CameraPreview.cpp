#include "yqlora/editor/CameraPreview.hpp"

#include "yqlora/camera/CameraRig.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora::editor {

namespace {

const CameraRig* enabledRig(const Node& node)
{
    for (const CameraRig* rig : node.getComponents<CameraRig>()) {
        if (rig->activeAndEnabled()) {
            return rig;
        }
    }

    return nullptr;
}

} // namespace

std::optional<CameraPose> shownRigPose(const CameraRig& rig)
{
    const Node* node = rig.owner();
    const Scene* scene = node ? node->scene() : nullptr;

    return scene && scene->playing() ? std::optional(rig.pose()) : rig.restPose();
}

std::optional<CameraPreview> cameraPreviewOf(const Node* selected)
{
    if (!selected) {
        return std::nullopt;
    }
    const auto* camera = dynamic_cast<const Camera3D*>(selected);
    const CameraRig* rig = enabledRig(*selected);
    if (!rig) {
        return camera ? std::optional(CameraPreview{camera, std::nullopt}) : std::nullopt;
    }
    const Scene* scene = selected->scene();
    if (!camera && scene) {
        const RenderSystem* render = scene->system<RenderSystem>();
        camera = render ? render->mainCamera() : nullptr;
    }
    const auto pose = shownRigPose(*rig);
    if (!camera || !pose) {
        return std::nullopt;
    }

    return CameraPreview{camera, pose};
}

} // namespace yqlora::editor
