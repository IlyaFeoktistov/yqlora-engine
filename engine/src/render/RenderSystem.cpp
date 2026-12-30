#include "yqlora/render/RenderSystem.hpp"

#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/Decal.hpp"
#include "yqlora/render/Environment.hpp"
#include "yqlora/render/GiVolume.hpp"
#include "yqlora/render/ImpostorIndex.hpp"
#include "yqlora/render/Light3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <limits>

namespace yqlora {

RenderSystem::RenderSystem(Scene& scene)
    : SceneSystem(scene)
{
}

RenderSystem::~RenderSystem() = default;

ImpostorIndex& RenderSystem::impostors() const
{
    if (!m_impostors) {
        m_impostors = std::make_unique<ImpostorIndex>();
    }

    return *m_impostors;
}

std::vector<Camera3D*> RenderSystem::cameras() const
{
    std::vector<Camera3D*> result;
    std::ranges::copy_if(m_cameras, std::back_inserter(result), [](const Camera3D* camera) {
        return camera->activeInHierarchy();
    });
    std::ranges::stable_sort(result, std::less<>{}, &Camera3D::order);

    return result;
}

Camera3D* RenderSystem::mainCamera() const
{
    const auto active = cameras();

    return active.empty() ? nullptr : active.front();
}

std::vector<Light3D*> RenderSystem::lights() const
{
    std::vector<Light3D*> result;
    std::ranges::copy_if(m_lights, std::back_inserter(result), [](const Light3D* light) {
        return light->activeInHierarchy();
    });

    return result;
}

Environment* RenderSystem::environment() const
{
    const auto found = std::ranges::find_if(m_environments, [](const Environment* environment) {
        return environment->activeInHierarchy();
    });

    return found != m_environments.end() ? *found : nullptr;
}

bool RenderSystem::takeReport(RenderReport report) const
{
    const auto index = static_cast<std::size_t>(report);
    const bool first = !m_reported.test(index);
    m_reported.set(index);

    return first;
}

std::optional<int> orderToBecomeMain(const RenderSystem& render, const Camera3D& camera)
{
    const Camera3D* main = render.mainCamera();
    if (!camera.activeInHierarchy() || !main || main == &camera || main->order() == std::numeric_limits<int>::min()) {
        return std::nullopt;
    }

    return main->order() - 1;
}

void RenderSystem::addCamera(Camera3D& camera)
{
    m_cameras.push_back(&camera);
}

void RenderSystem::removeCamera(const Camera3D& camera)
{
    std::erase(m_cameras, &camera);
}

void RenderSystem::addLight(Light3D& light)
{
    m_lights.push_back(&light);
}

void RenderSystem::removeLight(const Light3D& light)
{
    std::erase(m_lights, &light);
}

void RenderSystem::addEnvironment(Environment& environment)
{
    m_environments.push_back(&environment);
}

void RenderSystem::removeEnvironment(const Environment& environment)
{
    std::erase(m_environments, &environment);
}

void RenderSystem::addGiVolume(GiVolume& volume)
{
    if (std::ranges::find(m_giVolumes, &volume) == m_giVolumes.end()) {
        m_giVolumes.push_back(&volume);
    }
}

void RenderSystem::removeGiVolume(const GiVolume& volume)
{
    std::erase(m_giVolumes, &volume);
}

void GiVolume::onEnterScene()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (RenderSystem* render = scene ? scene->system<RenderSystem>() : nullptr) {
        render->addGiVolume(*this);
    }
}

void GiVolume::onExitScene()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (RenderSystem* render = scene ? scene->system<RenderSystem>() : nullptr) {
        render->removeGiVolume(*this);
    }
}

void RenderSystem::addDecal(Decal& decal)
{
    if (std::ranges::find(m_decals, &decal) == m_decals.end()) {
        m_decals.push_back(&decal);
    }
}

void RenderSystem::removeDecal(const Decal& decal)
{
    std::erase(m_decals, &decal);
}

void Decal::onEnterScene()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (RenderSystem* render = scene ? scene->system<RenderSystem>() : nullptr) {
        render->addDecal(*this);
    }
}

void Decal::onExitScene()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (RenderSystem* render = scene ? scene->system<RenderSystem>() : nullptr) {
        render->removeDecal(*this);
    }
}

} // namespace yqlora
