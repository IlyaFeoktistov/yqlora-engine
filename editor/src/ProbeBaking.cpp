#include "yqlora/editor/ProbeBaking.hpp"

#include "yqlora/audio/AcousticProbeData.hpp"
#include "yqlora/audio/AcousticProbes.hpp"
#include "yqlora/audio/AcousticScene.hpp"
#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AudioRuntime.hpp"
#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/audio/ProbeBake.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/ComponentSnapshot.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <filesystem>
#include <format>

namespace yqlora::editor {

namespace {

namespace fs = std::filesystem;

// Новый файл проб: рядом со сценой, "<сцена> Acoustics.yprobes", с номером,
// если имя занято.
fs::path newProbeFile(const Project& project, const fs::path& scene)
{
    const std::string stem = toUtf8(scene.stem()) + " Acoustics";
    fs::path relative = scene.parent_path() / fromUtf8(stem + std::string(kAcousticProbesFileExtension));
    std::error_code ec;
    for (int number = 2; fs::exists(project.directory() / relative, ec); ++number) {
        relative = scene.parent_path() / fromUtf8(std::format("{} {}{}", stem, number, kAcousticProbesFileExtension));
    }

    return relative;
}

AcousticProbes* findProbes(EditorSession& session, NodeId nodeId, ComponentId componentId)
{
    Node* node = session.findNode(nodeId);
    if (!node) {
        return nullptr;
    }
    for (const auto& component : node->components()) {
        if (component->id() == componentId) {
            return dynamic_cast<AcousticProbes*>(component.get());
        }
    }

    return nullptr;
}

} // namespace

ProbeBaking::ProbeBaking(EditorSession& session)
    : m_session(session)
{
}

ProbeBaking::~ProbeBaking()
{
    cancel();
    if (m_worker.joinable()) {
        m_worker.join();
    }
    if (m_geometry) {
        m_geometry->release();
    }
}

bool ProbeBaking::start(AcousticProbes& probes)
{
    if (running() || m_session.playing() || !m_session.project() || m_session.scenePath().empty()) {
        return false;
    }
    EngineServices& services = m_session.services();
    const Acoustics& acoustics = services.audio().acoustics();
    PhysicsWorld* physics = m_session.scene().system<PhysicsWorld>();
    if (!acoustics.ready() || !physics || !probes.owner()) {
        return false;
    }
    const LayerMask layers = audioSettingsOf(services).occlusionLayers();
    m_geometry = std::make_unique<AcousticSceneData>(buildAcousticScene(acoustics, [&](const auto& visit) {
        physics->forEachStaticTriangle(layers, visit, kAcousticTerrainCell);
    }));
    std::vector<ProbePoint> points = placeProbes(
        acoustics,
        *m_geometry,
        {probes.volume(), probes.spacing, probes.height}
    );
    dropProbesInside(points, *physics, layers);
    m_node = probes.owner()->id();
    m_component = probes.id();
    m_cancel = false;
    m_done = false;
    m_progress = 0.0f;
    m_result.reset();
    m_worker = std::thread([this, &acoustics, points = std::move(points)] {
        auto data = bakeAcousticProbes(acoustics, *m_geometry, points, m_cancel, [this](float fraction) {
            m_progress = fraction;
        });
        if (data) {
            std::lock_guard lock(m_resultLock);
            m_result = std::make_unique<AcousticProbeData>(std::move(*data));
        }
        m_done = true;
    });

    return true;
}

bool ProbeBaking::bakes(const AcousticProbes& probes) const
{
    return running() && probes.id() == m_component && probes.owner() && probes.owner()->id() == m_node;
}

void ProbeBaking::cancel()
{
    m_cancel = true;
}

void ProbeBaking::update()
{
    if (!running() || !m_done) {
        return;
    }
    m_worker.join();
    m_geometry->release();
    m_geometry.reset();
    std::unique_ptr<AcousticProbeData> result;
    {
        std::lock_guard lock(m_resultLock);
        result = std::move(m_result);
    }
    if (result) {
        finish(*result);
    } else if (!m_cancel) {
        log::warn("Acoustic probes are not baked: no floor in their box to stand on, or Steam Audio failed");
    }
}

void ProbeBaking::finish(const AcousticProbeData& data)
{
    AcousticProbes* probes = findProbes(m_session, m_node, m_component);
    std::optional<Project>& project = m_session.project();
    if (!probes || !project || m_session.playing()) {
        log::warn("Acoustic probes are baked, but their component is gone: nothing is written");

        return;
    }
    ResourceDatabase& database = project->resources();
    // Прежний файл компонента переписывается: его ID и ссылки на него остаются.
    std::optional<fs::path> relative = probes->data.id != 0 ? database.path(probes->data.id) : std::nullopt;
    if (!relative || relative->extension() != kAcousticProbesFileExtension) {
        relative = newProbeFile(*project, m_session.scenePath());
    }
    if (!writeAcousticProbeFile(project->directory() / *relative, data)) {
        log::error("Cannot write '{}'", toUtf8(*relative));

        return;
    }
    const ResourceId id = database.add(*relative);
    m_session.resources().reload(id);
    log::info("Sound baked into {} probes: '{}'", data.probeCount, toUtf8(*relative));
    if (probes->data.id == id) {
        return;
    }
    const ComponentSnapshot before(m_session.registry(), *probes);
    probes->data = Ref<AcousticProbesAsset>{id};
    m_session.finishEdit();
    m_session.editing().commitComponentEdit(*probes, before);
    m_session.finishEdit();
}

} // namespace yqlora::editor
