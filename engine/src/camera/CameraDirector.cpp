#include "yqlora/camera/CameraDirector.hpp"

#include "yqlora/camera/CameraRig.hpp"
#include "yqlora/camera/CameraSystem.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <tuple>

namespace yqlora {

namespace {

CameraSystem* systemOf(const Component& component)
{
    Node* node = component.owner();
    Scene* scene = node ? node->scene() : nullptr;

    return scene ? scene->system<CameraSystem>() : nullptr;
}

ComponentRef<CameraRig> refOf(const CameraRig* rig)
{
    return rig ? ComponentRef<CameraRig>{rig->owner()->id(), rig->id()} : ComponentRef<CameraRig>{};
}

} // namespace

void CameraDirector::setDefaultBlend(const CameraBlend& blend)
{
    m_defaultBlend = {blend.curve, std::max(blend.seconds, 0.0f)};
}

const CameraRig* CameraDirector::choose(std::span<CameraRig* const> rigs) const
{
    const CameraRig* best = nullptr;
    for (const CameraRig* rig : rigs) {
        if (!rig->activeAndEnabled() || rig->owner() == owner()) {
            continue;
        }
        const auto rank = [](const CameraRig* each) {
            return std::tuple(each->priority(), each->m_enableOrder);
        };
        if (!best || rank(rig) > rank(best)) {
            best = rig;
        }
    }

    return best;
}

void CameraDirector::direct(std::span<CameraRig* const> rigs, float deltaSeconds, float unscaledDelta)
{
    auto* camera = dynamic_cast<Camera3D*>(owner());
    if (!camera) {
        return;
    }
    // Угол, который поставила игра, а не режиссёр, - теперь свой у камеры.
    if (m_writtenFov != camera->fovDegrees()) {
        m_baseFov = camera->fovDegrees();
    }

    const CameraRig* rig = choose(rigs);
    const ComponentRef<CameraRig> chosen = refOf(rig);
    const bool changed = chosen != m_active;
    if (changed) {
        const ComponentRef<CameraRig> previous = m_active;
        m_active = chosen;
        // Переход начинается оттуда, где камера сейчас, и посреди прежнего.
        m_from = cameraPoseOf(*camera);
        m_blend = rig ? rig->blendFrom(m_defaultBlend) : CameraBlend{};
        m_elapsed = 0.0f;
        m_blending = rig && cameraBlendProgress(m_blend, 0.0f) < 1.0f;
        onRigChanged.emit(
            ComponentRef<>{previous.node, previous.component},
            ComponentRef<>{chosen.node, chosen.component}
        );
    }
    if (!rig) {
        return;
    }

    CameraPose target = rig->pose();
    if (target.fov <= 0.0f) {
        target.fov = m_baseFov;
    }
    CameraPose pose = target;
    if (m_blending) {
        if (!changed) {
            m_elapsed += rig->unscaledTime() ? unscaledDelta : deltaSeconds;
        }
        const float progress = cameraBlendProgress(m_blend, m_elapsed);
        m_blending = progress < 1.0f;
        pose = blendCameraPoses(m_from, target, progress);
    }
    placeCamera(*camera, pose);
    // Смена рига без перехода - склейка: кадр не смазывается движением.
    if (changed && !m_blending) {
        camera->transform().markTeleported();
    }
    m_writtenFov = camera->fovDegrees();
}

void CameraDirector::onEnable()
{
    // Включённый заново режиссёр выбирает риг с нуля и ставит камеру сразу.
    m_active = {};
    m_blending = false;
    m_writtenFov.reset();
}

void CameraDirector::onEnterScene()
{
    if (CameraSystem* system = systemOf(*this)) {
        system->add(*this);
    }
}

void CameraDirector::onExitScene()
{
    if (CameraSystem* system = systemOf(*this)) {
        system->remove(*this);
    }
}

} // namespace yqlora
