#include "yqlora/scene/SceneRequests.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceReferences.hpp"
#include "yqlora/scene/PrefabExpansion.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/SceneBranches.hpp"

#include <algorithm>
#include <cassert>
#include <set>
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

// Префабы, экземпляры которых записаны в дереве json (и в добавленных в
// экземпляры узлах).
void collectRecordPrefabs(const nlohmann::json& json, std::vector<ResourceId>& out)
{
    if (json.is_object() && isPrefabRecord(json)) {
        out.push_back(recordPrefab(json));
    }
    if (json.is_structured()) {
        for (const nlohmann::json& item : json) {
            collectRecordPrefabs(item, out);
        }
    }
}

} // namespace

// Загрузка в фоне: что ещё ждёт и что уже пройдено.
struct SceneRequests::AsyncLoad {
    Ref<SceneFile> scene;
    ResourceReferences references;
    // Ресурсы, которые уже встретились; ждущие - чей файл ещё не прочитан или
    // чьи ссылки ещё не пройдены.
    std::set<ResourceId> seen;
    std::vector<ResourceId> waiting;
    // Сцены и префабы, чьи ссылки пройдены: экземпляр префаба разворачивается
    // без загрузки, только когда его префаб и вложенные - здесь.
    std::set<ResourceId> done;
    std::set<std::filesystem::path> files;

    void add(ResourceId id)
    {
        if (id != 0 && !builtin::isBuiltin(id) && !isRuntimeResource(id) && seen.insert(id).second) {
            waiting.push_back(id);
        }
    }
};

SceneRequests::SceneRequests(Scene& scene)
    : SceneSystem(scene)
{
}

SceneRequests::~SceneRequests() = default;

void SceneRequests::loadAsync(const Ref<SceneFile>& scene)
{
    m_pending.reset();
    m_async = std::make_unique<AsyncLoad>();
    addEngineResourceReferences(m_async->references);
    m_async->scene = scene;
    m_async->add(scene.id);
    m_progress = 0.0f;
}

void SceneRequests::stepAsync()
{
    const EngineServices& services = scene().services();
    ResourceCache& cache = services.resources();
    const Project* project = services.project();
    if (!project) {
        m_async.reset();
        m_progress = 1.0f;

        return;
    }
    cache.publishLoaded();
    AsyncLoad& load = *m_async;
    const ResourceDatabase& resources = project->resources();
    const ReferenceContext context{cache, resources, services.registry()};
    bool advanced = true;
    // Проход за проходом, пока что-то сдвигается: прочитанное сразу даёт
    // новые ссылки. Ждущее чтения в фоне остаётся до следующего кадра.
    while (advanced) {
        advanced = false;
        std::vector<ResourceId> waiting = std::exchange(load.waiting, {});
        bool blockedOnPrefabs = false;
        for (const ResourceId id : waiting) {
            const auto path = resources.path(id);
            if (!path) {
                // Нет в проекте: скажет загрузка сцены в конце.
                advanced = true;
                continue;
            }
            load.files.insert(*path);
            if (!cache.isLoaded(*path)) {
                cache.requestFile(*path);
                if (!cache.isLoaded(*path)) {
                    load.waiting.push_back(id);
                    continue;
                }
            }
            const auto [kind, data] = cache.shareAny(id);
            if (!data) {
                advanced = true;
                continue;
            }
            const SceneTree* tree = kind == kinds::kScene || kind == kinds::kPrefab
                                        ? static_cast<const SceneTree*>(data.get())
                                        : nullptr;
            if (tree) {
                std::vector<ResourceId> prefabs;
                collectRecordPrefabs(tree->root, prefabs);
                const bool ready = std::ranges::all_of(prefabs, [&](ResourceId prefab) {
                    return prefab == id || load.done.contains(prefab) || !resources.path(prefab);
                });
                if (!ready) {
                    for (const ResourceId prefab : prefabs) {
                        load.add(prefab);
                    }
                    load.waiting.push_back(id);
                    blockedOnPrefabs = true;
                    continue;
                }
            }
            if (const ReferenceFinder finder = load.references.find(kind)) {
                std::vector<ResourceId> ids;
                finder(data.get(), context, ids);
                for (const ResourceId reference : ids) {
                    load.add(reference);
                }
            }
            load.done.insert(id);
            advanced = true;
        }
        // Префабы, которые ждут друг друга (цикл), без чтения в фоне не
        // сдвинутся: их ссылки проходятся как есть, цикл скажет разворот.
        if (!advanced && blockedOnPrefabs && cache.loadsInFlight() == 0) {
            for (const ResourceId id : load.waiting) {
                load.done.insert(id);
            }
            advanced = !load.waiting.empty();
            load.waiting.clear();
        }
    }
    const auto loaded = std::ranges::count_if(load.files, [&](const std::filesystem::path& file) {
        return cache.isLoaded(file);
    });
    if (!load.files.empty()) {
        m_progress = std::max(m_progress, static_cast<float>(loaded) / static_cast<float>(load.files.size()));
    }
    if (!load.waiting.empty()) {
        return;
    }
    const Ref<SceneFile> file = load.scene;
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
