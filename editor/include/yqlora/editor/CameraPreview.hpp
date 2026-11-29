#pragma once

#include "yqlora/camera/CameraPose.hpp"

#include <optional>

namespace yqlora {
class Camera3D;
class CameraRig;
class Node;
} // namespace yqlora

namespace yqlora::editor {

// Что показывает превью камеры в углу окна сцены: вид camera, а если pose
// задана - вид из позы рига (настройки кадра при этом - у camera).
struct CameraPreview {
    const Camera3D* camera = nullptr;
    std::optional<CameraPose> pose;
};

// Поза рига, которую показывает редактор: в игре - где риг сейчас, в
// редактируемой сцене - где он встанет без ввода (CameraRig::restPose).
std::optional<CameraPose> shownRigPose(const CameraRig& rig);

// Превью выбранного узла. Узел с включённым ригом камеры - вид рига: в
// редактируемой сцене - где риг встанет без ввода (CameraRig::restPose), в
// игре - где он сейчас; настройки кадра - у камеры узла или, если узел не
// камера, у главной камеры сцены. Узел-камера без рига - его вид. Иначе, и
// у рига, которому встать некуда, превью нет.
std::optional<CameraPreview> cameraPreviewOf(const Node* selected);

} // namespace yqlora::editor
