#include "yqlora/import/PackageBuild.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/import/PackageEntry.hpp"
#include "yqlora/import/PackageWriter.hpp"
#include "yqlora/project/BuildSettings.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/ImpostorData.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceReferences.hpp"

#include <algorithm>
#include <deque>
#include <format>
#include <set>
#include <span>
#include <string_view>

namespace yqlora {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kStoppedMessage = "The build is stopped";

// Ссылка, которую ещё предстоит пройти, и кто на неё ссылается (для сообщений).
struct Pending {
    ResourceId id = 0;
    std::string from;
};

class PackageWalk {
public:
    PackageWalk(ResourceCache& cache, const Project& project, const TypeRegistry& registry, std::stop_token stop)
        : m_cache(cache)
        , m_project(project)
        , m_context{cache, project.resources(), registry}
        , m_stop(std::move(stop))
    {
        addEngineResourceReferences(m_references);
    }

    PackageContents run()
    {
        while (!m_pending.empty() && !m_stop.stop_requested()) {
            const Pending next = std::move(m_pending.front());
            m_pending.pop_front();
            visit(next);
        }

        return std::move(m_contents);
    }

    void addSettings()
    {
        const TypeRegistry& registry = m_context.registry;
        if (m_project.settings().get<GeneralSettings>().startupScene.id == 0) {
            m_contents.errors.push_back("The project has no startup scene (General > Startup scene)");
        }
        for (const auto& section : m_project.settings().sections()) {
            const TypeInfo* type = registry.find(section->typeName());
            if (!type) {
                continue;
            }
            std::vector<ResourceId> ids;
            for (const Property* property : registry.properties(*type)) {
                collectResourceIds(property->get(*section), ids);
            }
            push(ids, "project settings '" + type->settingsFile() + "'");
        }
    }

    void addAlwaysIncluded()
    {
        const ResourceDatabase& resources = m_project.resources();
        for (const std::string& folder : m_project.settings().get<BuildSettings>().alwaysInclude) {
            const fs::path relative = fromUtf8(folder).lexically_normal();
            std::error_code ec;
            if (folder.empty() || !fs::is_directory(m_project.directory() / relative, ec)) {
                m_contents.errors.push_back("Always include: '" + folder + "' is not a folder of the project");
                continue;
            }
            std::vector<ResourceId> ids;
            for (const auto& [id, path] : resources.paths()) {
                const auto [folderEnd, pathIt] = std::ranges::mismatch(relative, path);
                if (folderEnd == relative.end()) {
                    ids.push_back(id);
                }
            }
            push(ids, "Always include '" + folder + "'");
        }
    }

    // Корни обхода, кроме настроек.
    void addRoots(std::span<const ResourceId> ids, std::string_view from)
    {
        push({ids.begin(), ids.end()}, std::string(from));
    }

private:
    void push(const std::vector<ResourceId>& ids, const std::string& from)
    {
        for (const ResourceId id : ids) {
            if (id != 0 && !builtin::isBuiltin(id) && !isRuntimeResource(id) && !m_seen.contains(id)) {
                m_pending.push_back({id, from});
            }
        }
    }

    // Имя ресурса для сообщений: путь файла и ключ вложенного.
    std::string nameOf(ResourceId id) const
    {
        const ResourceDatabase& resources = m_project.resources();
        const auto path = resources.path(id);
        const std::string_view key = resources.key(id);

        return "'" + (path ? toGenericUtf8(*path) : std::format("{:016x}", id)) + "'"
               + (key.empty() ? std::string() : " (" + std::string(key) + ")");
    }

    void visit(const Pending& next)
    {
        if (!m_seen.insert(next.id).second) {
            return;
        }
        const ResourceId file = m_project.resources().fileOf(next.id);
        if (file == 0) {
            m_contents.errors.push_back(
                std::format("Resource {:016x}, referenced by {}, is not in the project", next.id, next.from)
            );

            return;
        }
        const auto [kind, data] = m_cache.shareAny(next.id);
        if (!data) {
            const ResourceStatus* status = m_cache.status(next.id);
            m_contents.errors.push_back(
                "Resource " + nameOf(next.id) + ", referenced by " + next.from + ", is not loaded"
                + (status && !status->message.empty() ? ": " + status->message : std::string())
            );

            return;
        }
        if (std::ranges::find(m_contents.files, file) == m_contents.files.end()) {
            m_contents.files.push_back(file);
            // Файл идёт в пакет целиком: ссылки всех его ресурсов тоже нужны.
            std::vector<ResourceId> others;
            for (const ResourceId other : m_cache.resourcesOf(file)) {
                if (m_cache.shareAny(other).data) {
                    others.push_back(other);
                }
            }
            push(others, nameOf(file));
            // Импостеры модели лежат рядом, и ссылок на них нет: идут с ней.
            if (const auto path = m_project.resources().path(file)) {
                const ResourceId impostors = m_project.resources().id(
                    fromUtf8(toGenericUtf8(*path) + std::string(kImpostorFileExtension))
                );
                push({impostors}, nameOf(file));
            }
        }
        if (const ReferenceFinder finder = m_references.find(kind)) {
            std::vector<ResourceId> ids;
            finder(data.get(), m_context, ids);
            push(ids, nameOf(next.id));
        }
    }

    ResourceCache& m_cache;
    const Project& m_project;
    ReferenceContext m_context;
    std::stop_token m_stop;
    ResourceReferences m_references;
    std::deque<Pending> m_pending;
    std::set<ResourceId> m_seen;
    PackageContents m_contents;
};

} // namespace

PackageContents collectPackageFiles(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    std::stop_token stop
)
{
    PackageWalk walk(cache, project, registry, std::move(stop));
    walk.addSettings();
    walk.addAlwaysIncluded();

    return walk.run();
}

PackageContents collectReachableFiles(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    std::span<const ResourceId> roots
)
{
    PackageWalk walk(cache, project, registry, {});
    walk.addRoots(roots, "the exported resources");

    return walk.run();
}

bool buildPackage(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    const fs::path& output,
    std::vector<std::string>& errors,
    const PackageBuildControl& control
)
{
    const auto stopped = [&] {
        if (control.stop.stop_requested()) {
            errors.push_back(std::string(kStoppedMessage));

            return true;
        }

        return false;
    };
    PackageContents contents = collectPackageFiles(cache, project, registry, control.stop);
    errors = std::move(contents.errors);
    if (stopped() || !errors.empty()) {
        return false;
    }
    PackageWriter writer(output);
    for (std::size_t i = 0; i < contents.files.size(); ++i) {
        if (stopped()) {
            return false;
        }
        std::string error;
        auto entry = packageEntryOf(cache, project, contents.files[i], error);
        if (!entry) {
            errors.push_back(std::move(error));

            return false;
        }
        if (!writer.add(std::move(entry->file), entry->bytes)) {
            errors.push_back(writer.error());

            return false;
        }
        if (control.progress) {
            control.progress(i + 1, contents.files.size());
        }
    }
    if (!writer.finish(project.name(), project.settings().values())) {
        errors.push_back(writer.error());

        return false;
    }

    return true;
}

} // namespace yqlora
