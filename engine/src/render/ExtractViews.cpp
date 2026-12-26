#include "yqlora/render/FrameBuilder.hpp"
#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/render/PostProcessSystem.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Scene.hpp"

#include <array>

namespace yqlora {

std::vector<ViewData> extractViews(const RenderSystem& render, float aspect)
{
    std::vector<ViewData> views;
    for (const Camera3D* camera : render.cameras()) {
        views.push_back(cameraView(*camera, aspect));
    }

    return views;
}

ViewData cameraView(const Camera3D& camera, float aspect)
{
    return {
        .camera =
            {
                .view = camera.viewMatrix(),
                .projection = camera.projectionMatrix(aspect),
                .position = camera.worldPosition(),
            },
        .clear = camera.clear(),
        .background = math::srgbToLinear(camera.background()),
        .mask = camera.cullingMask(),
        .exposure = viewExposure(&camera),
        .postProcess = viewPostProcess(camera.scene(), &camera, camera.worldPosition()),
        .cameraNode = camera.id(),
        .cameraTeleports = camera.teleportsInHierarchy(),
    };
}

ViewData cameraView(const Camera3D& camera, float aspect, const Pose& pose, float fovDegrees)
{
    ViewData view = cameraView(camera, aspect);
    view.camera.view = glm::inverse(glm::translate(Mat4(1.0f), pose.position) * glm::mat4_cast(pose.rotation));
    view.camera.position = pose.position;
    view.postProcess = viewPostProcess(camera.scene(), &camera, pose.position);
    if (fovDegrees > 0.0f) {
        view.camera
            .projection = math::perspective(glm::radians(fovDegrees), aspect, camera.nearPlane(), camera.farPlane());
    }

    return view;
}

PostProcessEffects viewPostProcess(const Scene* scene, const Camera3D* camera, const Vec3& point)
{
    const PostProcessSystem* system = scene ? scene->system<PostProcessSystem>() : nullptr;
    if (!system) {
        return camera ? blendPostProcess({}, std::array{PostProcessLayer{&camera->postProcess()}})
                      : PostProcessEffects{};
    }

    PostProcessEffects effects = system->settingsAt(camera, point);
    // Фокус на узле: расстояние до него этим кадром.
    const NodeId focus = effects.depthOfField.focusNode.id;
    if (const auto* node = focus != 0 ? dynamic_cast<const Node3D*>(scene->find(focus)) : nullptr) {
        effects.depthOfField.focusDistance = glm::length(node->worldPosition() - point);
    }

    return effects;
}

ViewExposure viewExposure(const Camera3D* camera)
{
    if (!camera) {
        return {.factor = exposureFactor(kDefaultCameraExposure), .toneMapping = kDefaultCameraToneMapping};
    }

    return {.factor = exposureFactor(camera->exposure()), .toneMapping = camera->toneMapping()};
}

} // namespace yqlora
