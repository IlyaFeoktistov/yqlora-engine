#pragma once

#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {
class Project;
class ResourceCache;
class TypeRegistry;
} // namespace yqlora

namespace yqlora::editor {

// Архив исходников проекта или его части (.yexport): zip с путями от папки
// проекта, его открывает любой архиватор. Рядом с файлами - их .meta и опись
// (kExportManifestFile).
inline constexpr std::string_view kExportExtension = ".yexport";
inline constexpr std::string_view kExportManifestFile = "yexport.json";

enum class ExportKind {
    // Весь проект: распаковывается в новую папку проекта.
    Project,
    // Сцена или префаб со всем, что им нужно: распаковывается в открытый проект.
    Resources,
};

// Файл архива. У ресурса - его ID и ID вложенных, как в .meta; у прочих
// (исходники скриптов, файл проекта, настройки) ID нет.
struct ExportedFile {
    // Путь от папки проекта.
    std::filesystem::path path;
    ResourceId id = 0;
    std::map<std::string, ResourceId> subresources{};
};

// Опись архива.
struct ExportManifest {
    ExportKind kind = ExportKind::Resources;
    std::vector<ExportedFile> files;
};

// Весь проект без папки сборки (.build), скрытых файлов и папок (.git) и
// .meta: они идут вместе со своими ресурсами.
ExportManifest projectExport(const Project& project);

// Ресурс root (сцена или префаб) и всё, до чего можно дойти по его ссылкам
// (как у пакета игры), и исходники скриптов его компонентов вместе с
// файлами проекта, которые они подключают (#include "..."). cache - кэш с
// загрузчиками импорта, registry - вместе с модулем игры. nullopt с
// причинами в errors, если чего-то нет: архив без этого был бы неполон.
std::optional<ExportManifest> resourceExport(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    ResourceId root,
    std::vector<std::string>& errors
);

// Пишет архив file: файлы описи из папки проекта directory, .meta ресурсов
// и опись. false с причиной в error; прежний файл тогда не тронут.
bool writeExport(
    const std::filesystem::path& file,
    const std::filesystem::path& directory,
    const ExportManifest& manifest,
    std::string& error
);

// Открытый архив: опись и файлы по путям.
class ExportArchive {
public:
    // nullptr с причиной в error, если это не zip, в нём нет описи или она
    // другой версии.
    static std::unique_ptr<ExportArchive> open(const std::filesystem::path& file, std::string& error);
    ~ExportArchive();

    ExportArchive(const ExportArchive&) = delete;
    ExportArchive& operator=(const ExportArchive&) = delete;

    const ExportManifest& manifest() const
    {
        return m_manifest;
    }

    // Байты файла path (путь от папки проекта); nullopt - его нет в архиве.
    std::optional<std::string> read(const std::filesystem::path& path) const;

private:
    ExportArchive();

    struct Zip;
    std::unique_ptr<Zip> m_zip;
    ExportManifest m_manifest;
};

} // namespace yqlora::editor

YQLORA_ENUM_NAMES(yqlora::editor::ExportKind, "Project", "Resources")
