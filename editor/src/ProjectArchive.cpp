#include "yqlora/editor/ProjectArchive.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/JsonId.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/TypeTexts.hpp"
#include "yqlora/import/PackageBuild.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceMeta.hpp"
#include "yqlora/scene/SceneBranches.hpp"

#include <miniz.h>

#include <array>
#include <deque>
#include <format>
#include <regex>
#include <set>

namespace yqlora::editor {

namespace {

namespace fs = std::filesystem;
using Json = nlohmann::json;

constexpr int kFirstFormatVersion = 1;
constexpr std::array<Migration, 0> kMigrations{};
constexpr FileFormat kFormat{"Yqlora export", kFirstFormatVersion, kMigrations};

constexpr const char* kKindKey = "kind";
constexpr const char* kFilesKey = "files";
constexpr const char* kPathKey = "path";
constexpr const char* kIdKey = "id";
constexpr const char* kSubresourcesKey = "subresources";
constexpr const char* kTypeKey = "type";
constexpr std::string_view kTemporarySuffix = ".tmp";

// Путь внутри проекта: относительный и не выходит наверх.
std::optional<fs::path> insideProject(const fs::path& file, const fs::path& directory)
{
    const fs::path relative = file.lexically_normal().lexically_relative(directory.lexically_normal());
    if (relative.empty() || *relative.begin() == "..") {
        return std::nullopt;
    }

    return relative;
}

ExportedFile exportedFile(const Project& project, const fs::path& path)
{
    ExportedFile file{.path = path};
    file.id = project.resources().id(path);
    if (file.id != 0) {
        file.subresources = project.resources().subresources(file.id);
    }

    return file;
}

// Имена типов во всех объектах дерева сцены: узлы, компоненты, добавленные
// в экземпляр префаба.
void collectTypes(const Json& json, std::set<std::string>& types)
{
    if (json.is_object()) {
        if (const auto type = json.find(kTypeKey); type != json.end() && type->is_string()) {
            types.insert(type->get<std::string>());
        }
        for (const auto& [key, value] : json.items()) {
            collectTypes(value, types);
        }
    } else if (json.is_array()) {
        for (const Json& item : json) {
            collectTypes(item, types);
        }
    }
}

// Исходники скриптов и всё, что они подключают из проекта (#include "...":
// от папки файла, затем от папки проекта - так ищет сборка модуля игры).
void addSources(std::deque<fs::path> pending, const fs::path& directory, std::set<fs::path>& sources)
{
    static const std::regex kInclude(R"re(^\s*#\s*include\s*"([^"]+)")re");
    while (!pending.empty()) {
        const fs::path relative = pending.front();
        pending.pop_front();
        if (!sources.insert(relative).second) {
            continue;
        }
        const auto text = platform::readFile(directory / relative);
        if (!text) {
            continue;
        }
        std::size_t start = 0;
        while (start < text->size()) {
            std::size_t end = text->find('\n', start);
            end = end == std::string::npos ? text->size() : end;
            std::smatch match;
            const std::string line = text->substr(start, end - start);
            if (std::regex_search(line, match, kInclude)) {
                const fs::path included = fromUtf8(match[1].str());
                for (const fs::path& base : {(directory / relative).parent_path(), directory}) {
                    std::error_code ec;
                    if (fs::is_regular_file(base / included, ec)) {
                        if (const auto inside = insideProject(base / included, directory)) {
                            pending.push_back(*inside);
                        }
                        break;
                    }
                }
            }
            start = end + 1;
        }
    }
}

Json manifestToJson(const ExportManifest& manifest)
{
    Json json;
    kFormat.stamp(json);
    json[kKindKey] = enumName(manifest.kind);
    Json files = Json::array();
    for (const ExportedFile& file : manifest.files) {
        Json entry{{kPathKey, toGenericUtf8(file.path)}};
        if (file.id != 0) {
            entry[kIdKey] = idToJson(file.id);
        }
        if (!file.subresources.empty()) {
            Json nested = Json::object();
            for (const auto& [key, id] : file.subresources) {
                nested[key] = idToJson(id);
            }
            entry[kSubresourcesKey] = std::move(nested);
        }
        files.push_back(std::move(entry));
    }
    json[kFilesKey] = std::move(files);

    return json;
}

std::optional<ExportManifest> manifestFromJson(const Json& json, std::string& error)
{
    if (!json.is_object() || kFormat.compatibility(FileFormat::versionOf(json)) != FormatCompatibility::Current) {
        error = "the archive is made by another version of the engine";

        return std::nullopt;
    }
    ExportManifest manifest;
    const auto kind = enumFromName<ExportKind>(json.value(kKindKey, std::string()));
    const auto files = json.find(kFilesKey);
    if (!kind || files == json.end() || !files->is_array()) {
        error = "the list of files in the archive is damaged";

        return std::nullopt;
    }
    manifest.kind = *kind;
    for (const Json& entry : *files) {
        ExportedFile file;
        const fs::path path = fromUtf8(entry.value(kPathKey, std::string())).lexically_normal();
        // Путь из архива не выходит из папки, куда его распаковывают.
        if (path.empty() || path.has_root_path() || *path.begin() == "..") {
            error = "the archive has a file outside its folder";

            return std::nullopt;
        }
        file.path = path;
        if (const auto id = entry.find(kIdKey); id != entry.end()) {
            file.id = idFromJson(*id).value_or(0);
        }
        if (const auto nested = entry.find(kSubresourcesKey); nested != entry.end() && nested->is_object()) {
            for (const auto& [key, value] : nested->items()) {
                file.subresources[key] = idFromJson(value).value_or(0);
            }
        }
        manifest.files.push_back(std::move(file));
    }

    return manifest;
}

} // namespace

ExportManifest projectExport(const Project& project)
{
    ExportManifest manifest{.kind = ExportKind::Project, .files = {}};
    const fs::path& directory = project.directory();
    std::error_code ec;
    auto it = fs::recursive_directory_iterator(directory, ec);
    for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const std::string name = toUtf8(it->path().filename());
        if (name.empty() || name.front() == '.') {
            if (it->is_directory(ec)) {
                it.disable_recursion_pending();
            }
            continue;
        }
        if (it->is_regular_file(ec) && !isMetaFile(it->path())) {
            manifest.files.push_back(exportedFile(project, it->path().lexically_relative(directory)));
        }
    }

    return manifest;
}

std::optional<ExportManifest> resourceExport(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    ResourceId root,
    std::vector<std::string>& errors
)
{
    const ResourceId roots[] = {root};
    PackageContents contents = collectReachableFiles(cache, project, registry, roots);
    errors = std::move(contents.errors);
    if (!errors.empty()) {
        return std::nullopt;
    }
    ExportManifest manifest{.kind = ExportKind::Resources, .files = {}};
    std::set<std::string> types;
    for (const ResourceId file : contents.files) {
        manifest.files.push_back(exportedFile(project, *project.resources().path(file)));
        if (const SceneData* scene = cache.find<SceneData>(file)) {
            collectTypes(scene->root, types);
        } else if (const PrefabData* prefab = cache.find<PrefabData>(file)) {
            collectTypes(prefab->root, types);
        }
    }
    std::deque<fs::path> scripts;
    for (const std::string& name : types) {
        const TypeInfo* type = registry.find(name);
        const fs::path source = type ? scriptSourcePath(*type, project.directory()) : fs::path();
        if (const auto inside = source.empty() ? std::nullopt : insideProject(source, project.directory())) {
            scripts.push_back(*inside);
        }
    }
    std::set<fs::path> sources;
    addSources(std::move(scripts), project.directory(), sources);
    for (const fs::path& source : sources) {
        manifest.files.push_back({.path = source});
    }

    return manifest;
}

bool writeExport(const fs::path& file, const fs::path& directory, const ExportManifest& manifest, std::string& error)
{
    fs::path temporary = file;
    temporary += kTemporarySuffix;
    std::error_code ec;
    if (file.has_parent_path()) {
        fs::create_directories(file.parent_path(), ec);
    }
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_file(&zip, toUtf8(temporary).c_str(), 0)) {
        error = "cannot write '" + toUtf8(temporary) + "'";

        return false;
    }
    bool written = true;
    const auto add = [&](const fs::path& path, std::string_view bytes) {
        written = written
                  && mz_zip_writer_add_mem(
                      &zip,
                      toGenericUtf8(path).c_str(),
                      bytes.data(),
                      bytes.size(),
                      MZ_DEFAULT_COMPRESSION
                  );
    };
    for (const ExportedFile& exported : manifest.files) {
        const auto bytes = platform::readFile(directory / exported.path);
        if (!bytes) {
            error = "cannot read '" + toGenericUtf8(exported.path) + "'";
            written = false;
            break;
        }
        add(exported.path, *bytes);
        if (exported.id != 0) {
            if (const auto meta = platform::readFile(metaPathOf(directory / exported.path))) {
                add(metaPathOf(exported.path), *meta);
            }
        }
    }
    add(fromUtf8(kExportManifestFile), manifestToJson(manifest).dump(kJsonIndent));
    written = mz_zip_writer_finalize_archive(&zip) && written;
    mz_zip_writer_end(&zip);
    if (written) {
        fs::rename(temporary, file, ec);
        written = !ec;
    }
    if (!written) {
        if (error.empty()) {
            error = "cannot write '" + toUtf8(file) + "'";
        }
        fs::remove(temporary, ec);
    }

    return written;
}

struct ExportArchive::Zip {
    mz_zip_archive archive{};
    bool opened = false;

    ~Zip()
    {
        if (opened) {
            mz_zip_reader_end(&archive);
        }
    }
};

ExportArchive::ExportArchive()
    : m_zip(std::make_unique<Zip>())
{
}

ExportArchive::~ExportArchive() = default;

std::unique_ptr<ExportArchive> ExportArchive::open(const fs::path& file, std::string& error)
{
    std::unique_ptr<ExportArchive> archive(new ExportArchive());
    archive->m_zip->opened = mz_zip_reader_init_file(&archive->m_zip->archive, toUtf8(file).c_str(), 0);
    if (!archive->m_zip->opened) {
        error = "not a zip archive";

        return nullptr;
    }
    const auto text = archive->read(fromUtf8(kExportManifestFile));
    const auto json = text ? parseJson(*text) : std::nullopt;
    if (!json) {
        error = "not an export archive of the engine (no list of files)";

        return nullptr;
    }
    auto manifest = manifestFromJson(*json, error);
    if (!manifest) {
        return nullptr;
    }
    archive->m_manifest = std::move(*manifest);

    return archive;
}

std::optional<std::string> ExportArchive::read(const fs::path& path) const
{
    std::size_t size = 0;
    void* bytes = mz_zip_reader_extract_file_to_heap(&m_zip->archive, toGenericUtf8(path).c_str(), &size, 0);
    if (!bytes) {
        return std::nullopt;
    }
    std::string result(static_cast<const char*>(bytes), size);
    mz_free(bytes);

    return result;
}

} // namespace yqlora::editor
