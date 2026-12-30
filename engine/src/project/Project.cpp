#include "yqlora/project/Project.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/core/Version.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/resource/Package.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace yqlora {

namespace {

using Json = nlohmann::json;

// Версия 2 - перевод настроек проекта (ProjectSettings: галочки сборки
// модуля игры); в самом файле проекта ничего не меняется.
void settingsVersion2(Json&)
{
}

// Переводы файла проекта со старых версий. Сцены переводит их собственный
// формат в SceneSerializer, настройки - ProjectSettings.
constexpr int kFirstFormatVersion = 1;
constexpr std::array<Migration, 1> kMigrations{settingsVersion2};
constexpr FileFormat kFormat{"Project", kFirstFormatVersion, kMigrations};

// Ключи файла проекта.
constexpr const char* kNameKey = "name";
constexpr const char* kEngineVersionKey = "engine";

constexpr std::array<std::string_view, 2> kReservedNames{Project::fileName(), ProjectSettings::directoryName()};
constexpr std::array<std::string_view, 7> kSourceExtensions{".cpp", ".hpp", ".h", ".cc", ".cxx", ".hxx", ".inl"};

std::optional<Json> readFile(const std::filesystem::path& directory)
{
    const std::filesystem::path file = directory / Project::fileName();
    if (!std::filesystem::exists(file)) {
        return std::nullopt;
    }
    auto json = readJsonFile(file);
    if (!json || !json->is_object() || !json->contains(kNameKey) || !(*json)[kNameKey].is_string()) {
        log::warn("Project file in '{}' is broken", toUtf8(directory));

        return std::nullopt;
    }

    return json;
}

} // namespace

std::span<const std::string_view> Project::reservedNames()
{
    return kReservedNames;
}

std::span<const std::string_view> Project::sourceExtensions()
{
    return kSourceExtensions;
}

bool Project::isSource(const std::filesystem::path& path)
{
    const std::string extension = toUtf8(path.extension());

    return std::ranges::find(kSourceExtensions, extension) != kSourceExtensions.end();
}

int Project::formatVersion()
{
    return kFormat.current();
}

std::optional<Project> Project::open(const std::filesystem::path& directory, const TypeRegistry& registry)
{
    const auto json = readFile(directory);
    if (!json) {
        return std::nullopt;
    }
    if (kFormat.compatibility(FileFormat::versionOf(*json)) != FormatCompatibility::Current) {
        log::warn("Project in '{}' is not in the current format, upgrade it first", toUtf8(directory));

        return std::nullopt;
    }

    Project project;
    project.m_name = (*json)[kNameKey].get<std::string>();
    project.m_directory = directory;
    project.m_settings.load(registry, directory);
    project.scanResources();

    return project;
}

std::optional<Project> Project::openPackage(const std::filesystem::path& file, const TypeRegistry& registry)
{
    std::string error;
    std::shared_ptr<const Package> package = Package::open(file, error);
    if (!package) {
        log::error("Game package '{}' is not read: {}", toUtf8(file), error);

        return std::nullopt;
    }

    Project project;
    project.m_name = package->index().projectName;
    project.m_settings.load(registry, package->index().settings);
    for (const PackageFile& entry : package->index().files) {
        project.m_resources.restore(entry.path, entry.meta);
    }
    project.m_package = std::move(package);

    return project;
}

std::optional<Project> Project::create(
    const std::filesystem::path& directory,
    std::string name,
    const TypeRegistry& registry
)
{
    Project project;
    project.m_name = std::move(name);
    project.m_directory = directory;
    if (!project.save()) {
        return std::nullopt;
    }
    project.m_settings.load(registry, directory);
    project.scanResources();

    return project;
}

void Project::scanResources()
{
    m_resources.scan(m_directory, reservedNames(), sourceExtensions());
}

std::optional<ProjectInfo> Project::readInfo(const std::filesystem::path& directory)
{
    const auto json = readFile(directory);
    if (!json) {
        return std::nullopt;
    }
    ProjectInfo info;
    info.name = (*json)[kNameKey].get<std::string>();
    info.formatVersion = FileFormat::versionOf(*json);
    info.engineVersion = json->value(kEngineVersionKey, "");
    info.compatibility = kFormat.compatibility(info.formatVersion);

    return info;
}

bool Project::upgradeFile(const std::filesystem::path& directory)
{
    auto json = readFile(directory);
    if (!json || !kFormat.migrate(*json)) {
        return false;
    }
    (*json)[kEngineVersionKey] = engineVersion();

    return writeJsonFile(directory / fileName(), *json);
}

bool Project::save() const
{
    Json json;
    kFormat.stamp(json);
    json[kNameKey] = m_name;
    json[kEngineVersionKey] = engineVersion();

    return writeJsonFile(projectFile(), json);
}

Project Project::snapshot(const TypeRegistry& registry) const
{
    Project copy;
    copy.m_name = m_name;
    copy.m_directory = m_directory;
    copy.m_settings.load(registry, m_settings.values());
    copy.m_resources = m_resources;
    copy.m_package = m_package;

    return copy;
}

std::optional<std::filesystem::path> Project::startupScenePath() const
{
    const auto* general = m_settings.find(typeNameOf<GeneralSettings>());

    return general ? m_resources.path(static_cast<const GeneralSettings*>(general)->startupScene.id) : std::nullopt;
}

} // namespace yqlora
