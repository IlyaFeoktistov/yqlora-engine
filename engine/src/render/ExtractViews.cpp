#include "yqlora/render/FrameBuilder.hpp"
#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/render/RenderSystem.hpp"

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
    };
}

ViewData cameraView(const Camera3D& camera, float aspect, const Pose& pose, float fovDegrees)
{
    ViewData view = cameraView(camera, aspect);
    view.camera.view = glm::inverse(glm::translate(Mat4(1.0f), pose.position) * glm::mat4_cast(pose.rotation));
    view.camera.position = pose.position;
    if (fovDegrees > 0.0f) {
        view.camera
            .projection = math::perspective(glm::radians(fovDegrees), aspect, camera.nearPlane(), camera.farPlane());
    }

    return view;
}

ViewExposure viewExposure(const Camera3D* camera)
{
    if (!camera) {
        return {.factor = exposureFactor(kDefaultCameraExposure), .toneMapping = kDefaultCameraToneMapping};
    }

    return {.factor = exposureFactor(camera->exposure()), .toneMapping = camera->toneMapping()};
}

} // namespace yqlora
