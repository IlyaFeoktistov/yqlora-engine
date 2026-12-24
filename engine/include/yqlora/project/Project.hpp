#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/core/FormatCompatibility.hpp"
#include "yqlora/project/ProjectSettings.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

class Package;
class TypeRegistry;

// Что известно о проекте без его открытия: для списка проектов.
struct ProjectInfo {
    std::string name;
    int formatVersion = 0;
    // Версия движка, который сохранил проект последним. Пусто, если неизвестно.
    std::string engineVersion;
    // Старый формат переводится на текущий через upgradeProject.
    FormatCompatibility compatibility = FormatCompatibility::Unsupported;
};

// Проект - папка с файлом project.yqlora, настройками, сценами и ресурсами
// игры. Нужен и редактору, и запуску игры без редактора. Здесь только формат
// файлов проекта; проверка имени, стартовая сцена и удаление папки - дело редактора.
class YQLORA_API Project {
public:
    static constexpr std::string_view fileName()
    {
        return "project.yqlora";
    }

    // Всё, что собирается из проекта (модуль игры). Скрытая: ни ресурсы, ни
    // панель файлов её не видят, в git она не идёт.
    static constexpr std::string_view buildDirectoryName()
    {
        return ".build";
    }

    // Имена в корне папки проекта, которые не ресурсы игры: файл проекта и папка настроек.
    static std::span<const std::string_view> reservedNames();

    // Исходники C++ (скрипты): лежат где угодно в проекте и видны в панели
    // файлов, но не ресурсы - модуль игры собирается из них, а по ID на них
    // ничто не ссылается, поэтому и .meta у них нет.
    static std::span<const std::string_view> sourceExtensions();
    static bool isSource(const std::filesystem::path& path);

    // Версия формата проекта. Растёт при любой смене формата проекта или сцены.
    static int formatVersion();

    // Читает файл проекта и его настройки (разделы из registry), обходит
    // ресурсы (см. ResourceDatabase::scan). nullopt, если файла нет, он
    // испорчен или его формат не текущий. Реестр должен пережить проект.
    static std::optional<Project> open(const std::filesystem::path& directory, const TypeRegistry& registry);

    // Проект собранной игры из её пакета (.ypak): имя, настройки и ресурсы с
    // их ID - из пакета, папки проекта и .meta нет, папка проекта пустая.
    // nullopt с причиной в логе, если пакет не читается.
    static std::optional<Project> openPackage(const std::filesystem::path& file, const TypeRegistry& registry);

    // Пишет файл нового проекта в существующую папку, настройки - по
    // умолчанию. nullopt, если записать не удалось.
    static std::optional<Project> create(
        const std::filesystem::path& directory,
        std::string name,
        const TypeRegistry& registry
    );

    // Сведения из файла проекта, без обхода ресурсов. nullopt, если это не проект.
    static std::optional<ProjectInfo> readInfo(const std::filesystem::path& directory);

    // Переводит на текущий формат только файл проекта; сцены переводит
    // upgradeProject (ProjectUpgrade.hpp), она же вызывает эту функцию.
    static bool upgradeFile(const std::filesystem::path& directory);

    bool save() const;

    // Копия для чтения в другом потоке (сборка игры): та же папка, ресурсы,
    // как их знает проект сейчас, и текущие значения настроек, и не
    // сохранённые. Копия ничего не пишет: ни настроек, ни .meta при
    // загрузке (кэш ресурсов с MetaPolicy::ReadOnly).
    Project snapshot(const TypeRegistry& registry) const;

    const std::string& name() const
    {
        return m_name;
    }

    const std::filesystem::path& directory() const
    {
        return m_directory;
    }

    // Пакет, из которого открыт проект (openPackage); nullptr у проекта из папки.
    const Package* package() const
    {
        return m_package.get();
    }

    // Тот же пакет с долей во владении: для тех, кто читает его дольше
    // жизни проекта (загрузка в фоне).
    std::shared_ptr<const Package> sharedPackage() const
    {
        return m_package;
    }

    std::filesystem::path projectFile() const
    {
        return m_directory / fileName();
    }

    ProjectSettings& settings()
    {
        return m_settings;
    }

    const ProjectSettings& settings() const
    {
        return m_settings;
    }

    // Путь к стартовой сцене (GeneralSettings::startupScene) от папки
    // проекта. nullopt, если её нет.
    std::optional<std::filesystem::path> startupScenePath() const;

    ResourceDatabase& resources()
    {
        return m_resources;
    }

    const ResourceDatabase& resources() const
    {
        return m_resources;
    }

    // Обходит папку проекта заново (см. ResourceDatabase::scan): находит
    // файлы, добавленные и убранные мимо редактора.
    void scanResources();

private:
    std::string m_name;
    std::filesystem::path m_directory;
    ProjectSettings m_settings;
    ResourceDatabase m_resources;
    std::shared_ptr<const Package> m_package;
};

} // namespace yqlora
