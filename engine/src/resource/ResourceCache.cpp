#include "yqlora/resource/ResourceCache.hpp"

#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/Text.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/core/WorkerPool.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/BuiltinResourceTable.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/resource/ImportCache.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <algorithm>

namespace yqlora {

namespace fs = std::filesystem;

namespace {

std::string lowerExtension(const fs::path& file)
{
    return toLowerAscii(toUtf8(file.extension()));
}

} // namespace

ResourceCache::ResourceCache()
    : m_cookedFormats(std::make_unique<CookedFormats>())
    , m_importCache(std::make_shared<ImportCache>(*m_cookedFormats))
{
    addEngineCookedFormats(*m_cookedFormats);
}

ResourceCache::~ResourceCache()
{
    // Потоки - до записей: начатое дочитывается и отбрасывается.
    m_workers.reset();
}

void ResourceCache::addLoader(std::unique_ptr<ResourceLoader> loader)
{
    // Тот же формат уже читается (заглушка игры, CookedOnlyLoader): новый
    // загрузчик его заменяет.
    std::erase_if(m_loaders, [&](const std::shared_ptr<const ResourceLoader>& known) {
        return std::ranges::any_of(known->extensions(), [&](std::string_view extension) {
            return std::ranges::find(loader->extensions(), extension) != loader->extensions().end();
        });
    });
    m_loaders.push_back(std::move(loader));
}

const ResourceDatabase* ResourceCache::database() const
{
    return m_project ? &m_project->resources() : nullptr;
}

void ResourceCache::setProject(Project* project)
{
    m_project = project;
    // Прочитанное в фоне для прежнего проекта не выкладывается; источник и
    // кэш импорта - новые, прежние живут у ещё идущих задач.
    ++m_generation;
    m_inFlight.clear();
    m_source.reset();
    m_importCache = std::make_shared<ImportCache>(*m_cookedFormats);
    if (project && project->package()) {
        m_source = std::make_shared<PackageSource>(project->sharedPackage(), *m_cookedFormats);
    } else if (project) {
        const fs::path directory = project->directory();
        m_importCache->setFolders(directory, directory / Project::buildDirectoryName() / kImportCacheFolder);
        m_source = std::make_shared<ProjectFolderSource>(directory, m_importCache);
    }
    m_files.clear();
    std::erase_if(m_entries, [](const auto& entry) {
        return !builtin::isBuiltin(entry.first) && !isRuntimeResource(entry.first);
    });
}

std::string_view ResourceCache::kindOf(const fs::path& file) const
{
    const auto loader = loaderFor(file);

    return loader ? loader->kind() : std::string_view();
}

std::span<const ResourceId> ResourceCache::resourcesOf(ResourceId file)
{
    const auto path = m_project ? m_project->resources().path(file) : std::nullopt;
    if (!path) {
        return {};
    }
    if (!m_files.contains(*path)) {
        loadFile(*path);
    }

    return m_files.at(*path).ids;
}

std::span<const std::string_view> ResourceCache::nestedKindsOf(const fs::path& file) const
{
    const auto loader = loaderFor(file);

    return loader ? loader->nestedKinds() : std::span<const std::string_view>();
}

const ResourceStatus* ResourceCache::status(ResourceId id) const
{
    const auto it = m_entries.find(id);

    return it != m_entries.end() ? &it->second.status : nullptr;
}

bool ResourceCache::reload(ResourceId id)
{
    const auto path = m_project ? m_project->resources().path(id) : std::nullopt;
    if (!path) {
        return false;
    }
    loadFile(*path);

    return true;
}

std::size_t ResourceCache::reloadChanged()
{
    std::size_t reloaded = 0;
    std::vector<fs::path> forgotten;
    for (const auto& [file, entry] : m_files) {
        // Файл переименовали или удалили через редактор: его ресурсы найдутся
        // по новому пути при следующем обращении.
        if (!m_project || m_project->resources().id(file) == 0) {
            forgotten.push_back(file);
            continue;
        }
        const bool changed = m_source->stamp(file) != entry.stamp
                             || std::ranges::any_of(entry.dependencies, [](const auto& dependency) {
                                    return diskStampOf(dependency.first) != dependency.second;
                                });
        if (changed) {
            forgotten.push_back(file);
            ++reloaded;
        }
    }
    for (const fs::path& file : forgotten) {
        const bool known = m_project && m_project->resources().id(file) != 0;
        if (known) {
            loadFile(file);
            continue;
        }
        for (const ResourceId id : m_files[file].ids) {
            m_entries.erase(id);
        }
        m_files.erase(file);
    }
    // Ресурсы, которых не было в проекте: их могли добавить.
    std::erase_if(m_entries, [this](const auto& entry) {
        const bool inFile = std::ranges::any_of(m_files, [&](const auto& file) {
            return std::ranges::find(file.second.ids, entry.first) != file.second.ids.end();
        });

        return !inFile && !builtin::isBuiltin(entry.first) && entry.second.status.state == ResourceState::Missing;
    });

    return reloaded;
}

std::size_t ResourceCache::reloadDependents(ResourceId file)
{
    const auto path = m_project ? m_project->resources().path(file) : std::nullopt;
    if (!path) {
        return 0;
    }
    const fs::path full = (m_project->directory() / *path).lexically_normal();
    std::vector<fs::path> dependents;
    for (const auto& [loaded, entry] : m_files) {
        const bool reads = std::ranges::any_of(entry.dependencies, [&](const auto& dependency) {
            return dependency.first.lexically_normal() == full;
        });
        if (reads) {
            dependents.push_back(loaded);
        }
    }
    for (const fs::path& dependent : dependents) {
        loadFile(dependent);
    }

    return dependents.size();
}

const ResourceCache::Entry* ResourceCache::entryOf(ResourceId id)
{
    if (id == 0) {
        return nullptr;
    }
    const Entry* found = lookup(id);
    if (!found) {
        log::warn("Resource {:016x} is not in the project", id);
        setEntry(id, {{}, nullptr, {ResourceState::Missing, 0, "The resource is not in the project"}});
        found = &m_entries.at(id);
    }

    return found;
}

ResourceCache::Found ResourceCache::getData(ResourceId id, std::string_view kind)
{
    const Entry* entry = entryOf(id);
    if (!entry) {
        return {nullptr, 0};
    }
    const bool fits = entry->data && entry->kind == kind;

    return {fits ? entry->data.get() : nullptr, entry->status.revision};
}

std::shared_ptr<const void> ResourceCache::shareData(ResourceId id, std::string_view kind)
{
    const Entry* entry = entryOf(id);

    return entry && entry->kind == kind ? entry->data : nullptr;
}

ResourceCache::AnyData ResourceCache::shareAny(ResourceId id)
{
    const Entry* entry = entryOf(id);

    return entry && entry->data ? AnyData{entry->kind, entry->data} : AnyData{};
}

bool ResourceCache::replaceData(ResourceId id, std::string_view kind, std::shared_ptr<const void> data)
{
    const auto it = m_entries.find(id);
    if (builtin::isBuiltin(id) || it == m_entries.end() || !it->second.data || it->second.kind != kind) {
        return false;
    }
    setEntry(id, {it->second.kind, std::move(data), {ResourceState::Ready, 0, {}}});

    return true;
}

ResourceId ResourceCache::addRuntimeData(std::string_view kind, std::shared_ptr<const void> data)
{
    const ResourceId id = m_nextRuntime++;
    setEntry(id, {kind, std::move(data), {ResourceState::Ready, 0, {}}});

    return id;
}

bool ResourceCache::removeRuntime(ResourceId id)
{
    const auto it = m_entries.find(id);
    if (!isRuntimeResource(id) || it == m_entries.end() || !it->second.data) {
        return false;
    }
    // Запись остаётся без данных и с новой ревизией: кто держал копию, видит,
    // что ресурса больше нет, а лог не пишет про "нет в проекте".
    setEntry(id, {{}, nullptr, {ResourceState::Missing, 0, "The runtime resource was removed"}});

    return true;
}

std::string_view ResourceCache::loadedKind(ResourceId id)
{
    const Entry* entry = id != 0 ? lookup(id) : nullptr;

    return entry && entry->data ? entry->kind : std::string_view();
}

const ResourceCache::Entry* ResourceCache::lookup(ResourceId id)
{
    auto it = m_entries.find(id);
    if (it == m_entries.end() && builtin::isBuiltin(id) && makeBuiltin(id)) {
        it = m_entries.find(id);
    }
    if (it == m_entries.end()) {
        // Уже прочитанный файл, в котором ресурса нет, второй раз не читается:
        // изменения файла подхватит reloadChanged.
        const auto path = m_project ? m_project->resources().path(id) : std::nullopt;
        if (path && !m_files.contains(*path)) {
            loadFile(*path);
        }
        it = m_entries.find(id);
    }

    return it != m_entries.end() ? &it->second : nullptr;
}

bool ResourceCache::makeBuiltin(ResourceId id)
{
    const BuiltinResourceEntry* found = findBuiltinResource(id);
    if (!found) {
        return false;
    }
    setEntry(id, {found->kind, found->make(), {ResourceState::Ready, 0, {}}});

    return true;
}

void ResourceCache::updateImport(ResourceId file, const nlohmann::json& update)
{
    if (update.empty()) {
        return;
    }
    ResourceDatabase& database = m_project->resources();
    auto import = nlohmann::json::parse(database.importSettings(file), nullptr, false);
    if (!import.is_object()) {
        import = nlohmann::json::object();
    }
    nlohmann::json merged = import;
    merged.update(update);
    if (merged != import) {
        database.setImportSettings(file, merged.dump());
    }
}

std::vector<ResourceId> ResourceCache::nestedIds(ResourceId file, std::span<const std::string> keys)
{
    ResourceDatabase& database = m_project->resources();
    if (m_metaPolicy == MetaPolicy::Import) {
        return database.assignSubresources(file, keys);
    }
    const auto& known = database.subresources(file);
    std::vector<ResourceId> ids;
    ids.reserve(keys.size());
    for (const std::string& key : keys) {
        const auto found = known.find(key);
        ids.push_back(found != known.end() ? found->second : 0);
    }

    return ids;
}

void ResourceCache::loadFile(const fs::path& file)
{
    const ResourceId own = m_project->resources().id(file);
    ReadFile read{.generation = m_generation, .file = file, .stamp = m_source->stamp(file)};
    const auto loader = loaderFor(file);
    read.hasLoader = loader != nullptr;
    if (read.stamp.existed && loader) {
        LoadRequest fileRequest = request(own, file);
        if (!loader->threadSafe()) {
            fileRequest.pathOf = [this](ResourceId id) {
                const auto path = m_project->resources().path(id);

                return path ? m_project->directory() / *path : fs::path();
            };
        }
        read.result = m_source->load(*loader, std::move(fileRequest));
    }
    publishFile(std::move(read));
}

void ResourceCache::requestFile(const fs::path& file)
{
    if (!m_project || m_files.contains(file) || m_inFlight.contains(file)) {
        return;
    }
    const auto loader = loaderFor(file);
    const FileStamp stamp = m_source->stamp(file);
    if (!loader || !loader->threadSafe() || !stamp.existed) {
        loadFile(file);

        return;
    }
    if (!m_workers) {
        m_workers = std::make_unique<WorkerPool>();
    }
    m_inFlight.insert(file);
    ReadFile read{.generation = m_generation, .file = file, .stamp = stamp, .hasLoader = true};
    m_workers->post([this,
                     source = m_source,
                     loader,
                     request = request(m_project->resources().id(file), file),
                     read = std::move(read)]() mutable {
        read.result = source->load(*loader, std::move(request));
        const std::scoped_lock lock(m_readMutex);
        m_read.push_back(std::move(read));
    });
}

std::size_t ResourceCache::publishLoaded()
{
    std::vector<ReadFile> read;
    {
        const std::scoped_lock lock(m_readMutex);
        read.swap(m_read);
    }
    std::size_t published = 0;
    for (ReadFile& file : read) {
        // Прочитанное для прежнего проекта или файл, который уже загрузили
        // обращением к его ресурсу, - не выкладывается.
        if (file.generation != m_generation || !m_inFlight.erase(file.file) || m_files.contains(file.file)) {
            continue;
        }
        publishFile(std::move(file));
        ++published;
    }

    return published;
}

void ResourceCache::publishFile(ReadFile read)
{
    ResourceDatabase& database = m_project->resources();
    const fs::path& file = read.file;
    const ResourceId own = database.id(file);
    FileEntry loaded{.stamp = read.stamp};
    LoadResult& result = read.result;
    for (const fs::path& dependency : result.dependencies) {
        loaded.dependencies.emplace_back(dependency, diskStampOf(dependency));
    }
    if (loaded.stamp.existed && read.hasLoader && m_metaPolicy == MetaPolicy::Import) {
        updateImport(own, result.importUpdate);
    }

    // Новые записи собираются целиком, прежние заменяются только потом;
    // order - порядок ресурсов в файле.
    std::map<ResourceId, Entry> fresh;
    std::vector<ResourceId> order;
    const auto put = [&](ResourceId id, Entry entry) {
        if (!fresh.contains(id)) {
            order.push_back(id);
        }
        fresh[id] = std::move(entry);
    };
    const auto fail = [&](ResourceState state, std::string message) {
        put(own, {{}, nullptr, {state, 0, std::move(message)}});
    };
    if (!loaded.stamp.existed) {
        fail(ResourceState::Missing, "The file is missing");
    } else if (!read.hasLoader) {
        fail(ResourceState::Error, "No loader for files " + lowerExtension(file));
    } else if (!result.error.empty()) {
        fail(ResourceState::Error, std::move(result.error));
    } else {
        std::vector<std::string> keys;
        for (const LoadedResource& resource : result.resources) {
            if (!resource.key.empty()) {
                keys.push_back(resource.key);
            }
        }
        const std::vector<ResourceId> nested = nestedIds(own, keys);
        std::map<std::string_view, ResourceId> byKey;
        for (std::size_t i = 0; i < keys.size(); ++i) {
            byKey.emplace(keys[i], nested[i]);
        }
        auto nextNested = nested.begin();
        std::size_t notImported = 0;
        for (LoadedResource& resource : result.resources) {
            const ResourceId id = resource.key.empty() ? own : *nextNested++;
            if (id == 0) {
                ++notImported;
                continue;
            }
            const CookedFormat* format = m_cookedFormats->find(resource.kind);
            for (const NestedLink& link : resource.links) {
                const auto found = byKey.find(link.key);
                if (format && format->link && found != byKey.end() && found->second != 0) {
                    format->link(resource.data.get(), link.field, found->second);
                }
            }
            put(id, {resource.kind, std::move(resource.data), {ResourceState::Ready, 0, {}}});
        }
        if (notImported != 0) {
            log::warn(
                "Resource '{}': {} nested resources have no id in its .meta and are skipped; open the project in "
                "the editor to import them",
                toGenericUtf8(file),
                notImported
            );
        }
        if (!fresh.contains(own)) {
            fail(ResourceState::Error, "The file holds no resource of its own");
        }
    }

    // Ресурсы, которые были в файле раньше, а теперь их нет.
    if (const auto previous = m_files.find(file); previous != m_files.end()) {
        for (const ResourceId id : previous->second.ids) {
            if (!fresh.contains(id)) {
                put(id, {{}, nullptr, {ResourceState::Missing, 0, "The resource is not in the file any more"}});
            }
        }
    }
    for (const ResourceId id : order) {
        Entry& entry = fresh.at(id);
        if (entry.status.state == ResourceState::Missing) {
            log::warn("Resource '{}': {}", toGenericUtf8(file), entry.status.message);
        } else if (entry.status.state == ResourceState::Error) {
            log::error("Resource '{}' is not loaded: {}", toGenericUtf8(file), entry.status.message);
        }
        loaded.ids.push_back(id);
        setEntry(id, std::move(entry));
    }
    m_files[file] = std::move(loaded);
}

LoadRequest ResourceCache::request(ResourceId file, const fs::path& relative) const
{
    LoadRequest request{.file = m_project->directory() / relative, .relative = relative};
    const auto import = nlohmann::json::parse(m_project->resources().importSettings(file), nullptr, false);
    if (import.is_object()) {
        request.import = import;
    }

    return request;
}

std::shared_ptr<const ResourceLoader> ResourceCache::loaderFor(const fs::path& file) const
{
    const std::string extension = lowerExtension(file);
    for (const auto& loader : m_loaders) {
        if (std::ranges::find(loader->extensions(), extension) != loader->extensions().end()) {
            return loader;
        }
    }

    return nullptr;
}

void ResourceCache::setEntry(ResourceId id, Entry entry)
{
    entry.status.revision = ++m_lastRevision;
    m_entries[id] = std::move(entry);
}

} // namespace yqlora
