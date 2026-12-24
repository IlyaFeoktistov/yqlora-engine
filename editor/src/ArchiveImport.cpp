#include "yqlora/editor/ArchiveImport.hpp"

#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/JsonId.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/ProjectArchive.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ResourceMeta.hpp"

#include <format>
#include <set>

namespace yqlora::editor {

namespace {

namespace fs = std::filesystem;
using Json = nlohmann::json;

// Заменяет в JSON строки-ID из remap; true, если что-то заменилось.
bool rewriteIds(Json& json, const std::map<std::string, std::string>& remap)
{
    bool changed = false;
    if (json.is_string()) {
        if (const auto found = remap.find(json.get_ref<const std::string&>()); found != remap.end()) {
            json = found->second;
            changed = true;
        }
    } else if (json.is_structured()) {
        for (Json& item : json) {
            changed = rewriteIds(item, remap) || changed;
        }
    }

    return changed;
}

// Файл с переписанными ссылками: JSON-файлы движка пишут ID строками
// (idToJson), их и заменяем. Файл не JSON или без таких ID - как есть.
std::string rewritten(const std::string& bytes, const std::map<std::string, std::string>& remap)
{
    if (remap.empty()) {
        return bytes;
    }
    auto json = parseJson(bytes);
    if (!json || !rewriteIds(*json, remap)) {
        return bytes;
    }

    return json->dump(kJsonIndent) + '\n';
}

std::map<std::string, std::string> textRemap(const std::map<ResourceId, ResourceId>& remap)
{
    std::map<std::string, std::string> text;
    for (const auto& [from, to] : remap) {
        text[idToJson(from).get<std::string>()] = idToJson(to).get<std::string>();
    }

    return text;
}

// Свободное имя рядом: "name 2.ext", "name 3.ext"...
fs::path freeName(const fs::path& target, const fs::path& directory, const std::set<fs::path>& planned)
{
    for (int number = 2;; ++number) {
        fs::path candidate = target.parent_path()
                             / fromUtf8(
                                 toUtf8(target.stem()) + " " + std::to_string(number) + toUtf8(target.extension())
                             );
        std::error_code ec;
        if (!fs::exists(directory / candidate, ec) && !planned.contains(candidate)) {
            return candidate;
        }
    }
}

// Файл плана и то, что нужно для его записи.
struct Planned {
    ImportItem item;
    const ExportedFile* file = nullptr;
    std::string bytes;
    // Ещё считается тем же файлом, что лежит на месте.
    bool same = false;
    std::map<std::string, ResourceId> subresources{};
};

} // namespace

const char* importStatusKey(const ImportItem& item)
{
    if (item.skipped) {
        return "editor.import.skipped";
    }
    if (item.renamed && item.newId) {
        return "editor.import.renamedNewId";
    }
    if (item.renamed) {
        return "editor.import.renamed";
    }

    return item.newId ? "editor.import.newId" : "editor.import.added";
}

std::optional<ImportPlan> planImport(
    const ExportArchive& archive,
    const Project& project,
    const fs::path& folder,
    std::string& error
)
{
    if (archive.manifest().kind != ExportKind::Resources) {
        error = "this is an archive of a whole project: open it from the list of projects";

        return std::nullopt;
    }
    const ResourceDatabase& resources = project.resources();
    const fs::path& directory = project.directory();
    std::vector<Planned> planned;
    for (const ExportedFile& file : archive.manifest().files) {
        auto bytes = archive.read(file.path);
        if (!bytes) {
            error = "the archive has no file '" + toGenericUtf8(file.path) + "'";

            return std::nullopt;
        }
        Planned entry;
        entry.item.source = file.path;
        entry.item.target = (folder / file.path).lexically_normal();
        entry.item.archiveId = file.id;
        entry.file = &file;
        entry.bytes = std::move(*bytes);
        std::error_code ec;
        entry.same = fs::exists(directory / entry.item.target, ec);
        planned.push_back(std::move(entry));
    }

    // Решения "тот же файл" только снимаются, поэтому цикл кончается: каждый
    // проход заново раздаёт ID и сверяет содержимое с переписанными ссылками.
    ImportPlan plan{.folder = folder, .items = {}, .remap = {}};
    bool changed = true;
    while (changed) {
        changed = false;
        plan.remap.clear();
        std::set<ResourceId> taken;
        const auto allocate = [&](ResourceId wanted) {
            ResourceId id = wanted;
            while (id == 0 || resources.fileOf(id) != 0 || taken.contains(id)) {
                id = resources.freeId();
            }
            taken.insert(id);

            return id;
        };
        // Сначала те, что остаются на месте со своими ID: их ID заняты ими самими.
        for (Planned& entry : planned) {
            if (entry.item.archiveId == 0 || !entry.same) {
                continue;
            }
            entry.item.id = resources.id(entry.item.target);
            const auto& existing = resources.subresources(entry.item.id);
            taken.insert(entry.item.id);
            entry.subresources.clear();
            for (const auto& [key, id] : entry.file->subresources) {
                const auto found = existing.find(key);
                entry.subresources[key] = found != existing.end() ? found->second : 0;
                taken.insert(entry.subresources[key]);
            }
        }
        for (Planned& entry : planned) {
            if (entry.item.archiveId == 0) {
                continue;
            }
            if (!entry.same) {
                entry.item.id = allocate(entry.item.archiveId);
                entry.subresources.clear();
                for (const auto& [key, id] : entry.file->subresources) {
                    entry.subresources[key] = allocate(id);
                }
            }
            for (const auto& [key, id] : entry.file->subresources) {
                ResourceId& mapped = entry.subresources[key];
                if (mapped == 0) {
                    mapped = allocate(id);
                }
                if (mapped != id) {
                    plan.remap[id] = mapped;
                }
            }
            if (entry.item.id != entry.item.archiveId) {
                plan.remap[entry.item.archiveId] = entry.item.id;
            }
        }
        const auto remap = textRemap(plan.remap);
        for (Planned& entry : planned) {
            if (!entry.same) {
                continue;
            }
            const bool resource = entry.item.archiveId != 0;
            const auto existing = platform::readFile(directory / entry.item.target);
            const bool sameBytes = existing && *existing == rewritten(entry.bytes, remap);
            if (!sameBytes || (resource && entry.item.id == 0)) {
                entry.same = false;
                changed = true;
            }
        }
    }

    std::set<fs::path> targets;
    for (Planned& entry : planned) {
        ImportItem& item = entry.item;
        item.skipped = entry.same;
        item.newId = item.archiveId != 0
                     && (item.id != item.archiveId
                         || std::ranges::any_of(entry.file->subresources, [&](const auto& nested) {
                                return entry.subresources[nested.first] != nested.second;
                            }));
        std::error_code ec;
        if (!item.skipped && (fs::exists(directory / item.target, ec) || targets.contains(item.target))) {
            item.target = freeName(item.target, directory, targets);
            item.renamed = true;
        }
        targets.insert(item.target);
        plan.items.push_back(item);
    }

    return plan;
}

bool applyImport(const ExportArchive& archive, const ImportPlan& plan, const Project& project, std::string& error)
{
    const auto remap = textRemap(plan.remap);
    const fs::path& directory = project.directory();
    for (const ImportItem& item : plan.items) {
        if (item.skipped) {
            continue;
        }
        const auto bytes = archive.read(item.source);
        if (!bytes || !platform::writeFileAtomically(directory / item.target, rewritten(*bytes, remap))) {
            error = "cannot write '" + toGenericUtf8(item.target) + "'";

            return false;
        }
        if (item.archiveId == 0) {
            continue;
        }
        const auto metaText = archive.read(metaPathOf(item.source));
        ResourceMeta meta = (metaText ? parseResourceMeta(*metaText) : std::nullopt).value_or(ResourceMeta{});
        meta.id = item.id;
        for (auto& [key, id] : meta.subresources) {
            if (const auto mapped = plan.remap.find(id); mapped != plan.remap.end()) {
                id = mapped->second;
            }
        }
        meta.import = rewritten(meta.import, remap);
        if (const auto import = parseJson(meta.import)) {
            meta.import = import->dump();
        }
        if (!writeResourceMeta(directory / item.target, meta)) {
            error = "cannot write the meta of '" + toGenericUtf8(item.target) + "'";

            return false;
        }
    }

    return true;
}

bool extractProject(const ExportArchive& archive, const fs::path& directory, std::string& error)
{
    std::error_code ec;
    if (fs::exists(directory, ec) && !fs::is_empty(directory, ec)) {
        error = std::format("'{}' is not empty", toUtf8(directory));

        return false;
    }
    for (const ExportedFile& file : archive.manifest().files) {
        const auto bytes = archive.read(file.path);
        if (!bytes || !platform::writeFileAtomically(directory / file.path, *bytes)) {
            error = "cannot write '" + toGenericUtf8(file.path) + "'";

            return false;
        }
        if (const auto meta = file.id != 0 ? archive.read(metaPathOf(file.path)) : std::nullopt) {
            if (!platform::writeFileAtomically(metaPathOf(directory / file.path), *meta)) {
                error = "cannot write the meta of '" + toGenericUtf8(file.path) + "'";

                return false;
            }
        }
    }

    return true;
}

} // namespace yqlora::editor
