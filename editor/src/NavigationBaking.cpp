#include "yqlora/editor/NavigationBaking.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/import/NavigationBake.hpp"
#include "yqlora/navigation/NavigationMeshData.hpp"
#include "yqlora/navigation/NavigationRegion3D.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <filesystem>
#include <format>

namespace yqlora::editor {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kMapProperty = "map";

// Новый файл карты: рядом со сценой, "<сцена> Navigation.ynavmesh", с
// номером, если имя занято.
fs::path newMapFile(const Project& project, const fs::path& scene)
{
    const std::string stem = toUtf8(scene.stem()) + " Navigation";
    fs::path relative = scene.parent_path() / fromUtf8(stem + std::string(kNavigationMeshFileExtension));
    std::error_code ec;
    for (int number = 2; fs::exists(project.directory() / relative, ec); ++number) {
        relative = scene.parent_path() / fromUtf8(std::format("{} {}{}", stem, number, kNavigationMeshFileExtension));
    }

    return relative;
}

} // namespace

NavigationBaking::NavigationBaking(EditorSession& session)
    : m_session(session)
{
}

NavigationBaking::~NavigationBaking()
{
    cancel();
    if (m_worker.joinable()) {
        m_worker.join();
    }
}

bool NavigationBaking::start(NavigationRegion3D& region)
{
    if (running() || m_session.playing() || !m_session.project() || m_session.scenePath().empty()) {
        return false;
    }
    m_input = std::make_unique<NavigationBakeInput>(navigationBakeInput(m_session.scene(), region));
    m_region = region.id();
    m_cancel = false;
    m_done = false;
    m_progress = 0.0f;
    m_result.reset();
    m_error.clear();
    m_worker = std::thread([this] {
        std::string error;
        auto data = bakeNavigation(*m_input, error, &m_cancel, [this](float fraction) {
            m_progress = fraction;
        });
        {
            std::lock_guard lock(m_resultLock);
            if (data) {
                m_result = std::make_unique<NavigationMeshData>(std::move(*data));
            }
            m_error = std::move(error);
        }
        m_done = true;
    });

    return true;
}

bool NavigationBaking::bakes(const NavigationRegion3D& region) const
{
    return running() && region.id() == m_region;
}

void NavigationBaking::cancel()
{
    m_cancel = true;
}

void NavigationBaking::update()
{
    if (!running() || !m_done) {
        return;
    }
    m_worker.join();
    m_input.reset();
    std::unique_ptr<NavigationMeshData> result;
    std::string error;
    {
        std::lock_guard lock(m_resultLock);
        result = std::move(m_result);
        error = std::move(m_error);
    }
    // Отменённое не пишется, даже если успело дойти до конца.
    if (m_cancel) {
        return;
    }
    if (result) {
        finish(*result);
    } else {
        log::warn("Navigation is not baked: {}", error);
    }
}

void NavigationBaking::finish(const NavigationMeshData& data)
{
    auto* region = dynamic_cast<NavigationRegion3D*>(m_session.findNode(m_region));
    std::optional<Project>& project = m_session.project();
    if (!region || !project || m_session.playing()) {
        log::warn("Navigation is baked, but its region is gone: nothing is written");

        return;
    }
    ResourceDatabase& database = project->resources();
    // Прежний файл области переписывается: его ID и ссылки на него остаются.
    std::optional<fs::path> relative = region->map.id != 0 ? database.path(region->map.id) : std::nullopt;
    if (!relative || relative->extension() != kNavigationMeshFileExtension) {
        relative = newMapFile(*project, m_session.scenePath());
    }
    if (!writeNavigationMeshFile(project->directory() / *relative, data)) {
        log::error("Cannot write '{}'", toUtf8(*relative));

        return;
    }
    const ResourceId id = database.add(*relative);
    m_session.resources().reload(id);
    log::info("Navigation baked into {} layers: '{}'", data.layers.size(), toUtf8(*relative));
    if (region->map.id == id) {
        return;
    }
    const TypeInfo* type = m_session.registry().find(region->typeName());
    if (!type) {
        return;
    }
    const auto properties = m_session.registry().properties(*type);
    const auto property = std::ranges::find(properties, kMapProperty, &Property::name);
    if (property == properties.end()) {
        return;
    }
    // Отдельный шаг истории: отмена убирает карту из области.
    m_session.finishEdit();
    m_session.editing().setProperty(*region, **property, PropertyValue{ResourceRef{id}});
    m_session.finishEdit();
}

} // namespace yqlora::editor
