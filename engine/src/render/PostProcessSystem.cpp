#include "yqlora/render/PostProcessSystem.hpp"

#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/FogVolume.hpp"
#include "yqlora/render/GraphicsSettings.hpp"
#include "yqlora/render/PostProcessVolume.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

namespace {

PostProcessSystem* systemOf(const Component& component)
{
    Scene* scene = component.owner() ? component.owner()->scene() : nullptr;

    return scene ? scene->system<PostProcessSystem>() : nullptr;
}

} // namespace

void PostProcessVolume::onEnterScene()
{
    if (PostProcessSystem* system = systemOf(*this)) {
        system->add(*this);
    }
}

void PostProcessVolume::onExitScene()
{
    if (PostProcessSystem* system = systemOf(*this)) {
        system->remove(*this);
    }
}

void FogVolume::onEnterScene()
{
    if (PostProcessSystem* system = systemOf(*this)) {
        system->add(*this);
    }
}

void FogVolume::onExitScene()
{
    if (PostProcessSystem* system = systemOf(*this)) {
        system->remove(*this);
    }
}

void PostProcessSystem::add(FogVolume& volume)
{
    if (std::ranges::find(m_fogVolumes, &volume) == m_fogVolumes.end()) {
        m_fogVolumes.push_back(&volume);
    }
}

void PostProcessSystem::remove(const FogVolume& volume)
{
    std::erase(m_fogVolumes, &volume);
}

void PostProcessSystem::add(PostProcessVolume& volume)
{
    if (std::ranges::find(m_volumes, &volume) == m_volumes.end()) {
        m_volumes.push_back(&volume);
    }
}

void PostProcessSystem::remove(const PostProcessVolume& volume)
{
    std::erase(m_volumes, &volume);
}

PostProcessEffects PostProcessSystem::settingsAt(const Camera3D& camera) const
{
    return settingsAt(&camera, camera.worldPosition());
}

PostProcessEffects PostProcessSystem::settingsAt(const Camera3D* camera, const Vec3& point) const
{
    struct Covering {
        const PostProcessVolume* volume = nullptr;
        float weight = 0.0f;
    };
    std::vector<Covering> covering;
    for (const PostProcessVolume* volume : m_volumes) {
        const auto* node = dynamic_cast<const Node3D*>(volume->owner());
        if (!node || !volume->activeAndEnabled()) {
            continue;
        }
        const float weight = std::clamp(volume->weight, 0.0f, 1.0f) * zoneWeight(volume->shape, *node, point);
        if (weight > 0.0f) {
            covering.push_back({volume, weight});
        }
    }
    // При равном priority - в порядке входа в сцену.
    std::ranges::stable_sort(covering, {}, [](const Covering& entry) {
        return entry.volume->priority;
    });

    std::vector<PostProcessLayer> layers;
    layers.reserve(covering.size() + 1);
    if (camera) {
        layers.push_back({&camera->postProcess(), 1.0f});
    }
    for (const Covering& entry : covering) {
        layers.push_back({&entry.volume->settings, entry.weight});
    }

    return blendPostProcess(graphicsSettingsOf(scene().services()).postProcess, layers);
}

} // namespace yqlora
