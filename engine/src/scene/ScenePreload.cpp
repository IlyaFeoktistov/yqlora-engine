#include "yqlora/scene/ScenePreload.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/PrefabExpansion.hpp"
#include "yqlora/scene/SceneBranches.hpp"

#include <algorithm>

namespace yqlora {

namespace {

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

ScenePreload::ScenePreload(const EngineServices& services)
    : m_services(services)
{
    addEngineResourceReferences(m_references);
}

void ScenePreload::add(ResourceId id)
{
    if (id != 0 && !builtin::isBuiltin(id) && !isRuntimeResource(id) && m_seen.insert(id).second) {
        m_waiting.push_back(id);
    }
}

bool ScenePreload::step()
{
    ResourceCache& cache = m_services.resources();
    const Project* project = m_services.project();
    if (!project) {
        m_waiting.clear();
        m_progress = 1.0f;

        return true;
    }
    cache.publishLoaded();
    const ResourceDatabase& resources = project->resources();
    const ReferenceContext context{cache, resources, m_services.registry()};
    bool advanced = true;
    // Проход за проходом, пока что-то сдвигается: прочитанное сразу даёт
    // новые ссылки. Ждущее чтения в фоне остаётся до следующего шага.
    while (advanced) {
        advanced = false;
        std::vector<ResourceId> waiting = std::exchange(m_waiting, {});
        bool blockedOnPrefabs = false;
        for (const ResourceId id : waiting) {
            const auto path = resources.path(id);
            if (!path) {
                // Нет в проекте: скажет тот, кто будет его загружать.
                advanced = true;
                continue;
            }
            m_files.insert(*path);
            if (!cache.isLoaded(*path)) {
                cache.requestFile(*path);
                if (!cache.isLoaded(*path)) {
                    m_waiting.push_back(id);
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
                    return prefab == id || m_done.contains(prefab) || !resources.path(prefab);
                });
                if (!ready) {
                    for (const ResourceId prefab : prefabs) {
                        add(prefab);
                    }
                    m_waiting.push_back(id);
                    blockedOnPrefabs = true;
                    continue;
                }
            }
            if (const ReferenceFinder finder = m_references.find(kind)) {
                std::vector<ResourceId> ids;
                finder(data.get(), context, ids);
                for (const ResourceId reference : ids) {
                    add(reference);
                }
            }
            m_done.insert(id);
            advanced = true;
        }
        // Префабы, которые ждут друг друга (цикл), без чтения в фоне не
        // сдвинутся: их ссылки проходятся как есть, цикл скажет разворот.
        if (!advanced && blockedOnPrefabs && cache.loadsInFlight() == 0) {
            for (const ResourceId id : m_waiting) {
                m_done.insert(id);
            }
            advanced = !m_waiting.empty();
            m_waiting.clear();
        }
    }
    const auto loaded = std::ranges::count_if(m_files, [&](const std::filesystem::path& file) {
        return cache.isLoaded(file);
    });
    if (m_waiting.empty()) {
        m_progress = 1.0f;
    } else if (!m_files.empty()) {
        m_progress = std::max(m_progress, static_cast<float>(loaded) / static_cast<float>(m_files.size()));
    }

    return m_waiting.empty();
}

} // namespace yqlora
