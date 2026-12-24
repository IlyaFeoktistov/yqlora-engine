#include "yqlora/scene/SceneRequests.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/PrefabExpansion.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/SceneBranches.hpp"
#include "yqlora/scene/ScenePreload.hpp"

#include <cassert>
#include <vector>

namespace yqlora {

namespace {

// Ветка уровня из файла сцены; nullptr с причиной в логе. Пустая сцена -
// тоже nullptr, но загрузилась: loaded = true.
std::unique_ptr<Node> readLevel(const Scene& scene, ResourceId file, bool& loaded)
{
    loaded = false;
    const EngineServices& services = scene.services();
    const auto data = file != 0 ? services.resources().share<SceneData>(file) : nullptr;
    if (!data) {
        log::error("Scenes: scene {} is not loaded", file);

        return nullptr;
    }
    if (data->root.is_null()) {
        loaded = true;

        return nullptr;
    }
    const PrefabSources sources = PrefabSources::of(services);
    auto level = SceneBranches::read(services.registry(), data->root, BranchIds::FromFile, &sources);
    loaded = level != nullptr;

    return level;
}

} // namespace

// Загрузка в фоне: сцена и чтение её ресурсов.
struct SceneRequests::AsyncLoad {
    Ref<SceneFile> scene;
    ScenePreload preload;
};

SceneRequests::SceneRequests(Scene& scene)
    : SceneSystem(scene)
{
}

SceneRequests::~SceneRequests() = default;

void SceneRequests::loadAsync(const Ref<SceneFile>& scene)
{
    m_pending.reset();
    m_async = std::make_unique<AsyncLoad>(AsyncLoad{scene, ScenePreload(this->scene().services())});
    m_async->preload.add(scene.id);
    m_progress = 0.0f;
}

void SceneRequests::stepAsync()
{
    const bool done = m_async->preload.step();
    m_progress = m_async->preload.progress();
    if (!done) {
        return;
    }
    const Ref<SceneFile> file = m_async->scene;
    m_async.reset();
    m_progress = 1.0f;
    bool readable = false;
    auto level = readLevel(scene(), file.id, readable);
    if (readable) {
        replaceLevel(std::move(level), file);
    }
}

void SceneRequests::load(const Ref<SceneFile>& scene)
{
    m_pending = scene;
    m_async.reset();
    m_progress = 1.0f;
}

void SceneRequests::reload()
{
    load(m_currentScene);
}

Node* SceneRequests::current() const
{
    return m_level != 0 ? scene().find(m_level) : nullptr;
}

Node* SceneRequests::gameRoot() const
{
    Node* root = scene().root();

    return root && root->id() == m_root ? root : nullptr;
}

void SceneRequests::start(std::unique_ptr<Node> level, Ref<SceneFile> file)
{
    assert(!scene().inFrame() && "SceneRequests::start: not during a frame");
    m_pending.reset();
    m_async.reset();
    m_progress = 1.0f;
    auto root = std::make_unique<Node>(std::string(kGameRootName));
    m_root = root->id();
    const EngineServices& services = scene().services();
    const PrefabSources sources = PrefabSources::of(services);
    for (const Ref<Prefab>& global : generalSettingsOf(services).globalNodes) {
        if (auto node = SceneBranches::instantiate(services.registry(), global.id, sources)) {
            root->addChild(std::move(node));
        } else {
            log::error("Scenes: global node {} is not created (General > Global nodes)", global.id);
        }
    }
    m_level = level ? level->id() : 0;
    m_currentScene = file;
    if (level) {
        root->addChild(std::move(level));
    }
    scene().setRoot(std::move(root));
}

bool SceneRequests::start(const Ref<SceneFile>& file)
{
    bool loaded = false;
    auto level = readLevel(scene(), file.id, loaded);
    if (loaded) {
        start(std::move(level), file);
    }

    return loaded;
}

void SceneRequests::endFrame()
{
    if (m_async) {
        stepAsync();
    }
    if (!m_pending) {
        return;
    }
    const Ref<SceneFile> file = *std::exchange(m_pending, std::nullopt);
    bool loaded = false;
    auto level = readLevel(scene(), file.id, loaded);
    if (!loaded) {
        return;
    }
    replaceLevel(std::move(level), file);
}

void SceneRequests::replaceLevel(std::unique_ptr<Node> level, Ref<SceneFile> file)
{
    Node* root = gameRoot();
    if (!root) {
        // Игру начали не через start: дерево строится заново, как в start.
        start(std::move(level), file);

        return;
    }
    // Сначала старый уровень: у нового те же ID, если это та же сцена.
    if (Node* old = current()) {
        scene().destroy(*old);
    }
    m_level = level ? level->id() : 0;
    m_currentScene = file;
    if (level) {
        root->addChild(std::move(level));
    }
}

} // namespace yqlora
