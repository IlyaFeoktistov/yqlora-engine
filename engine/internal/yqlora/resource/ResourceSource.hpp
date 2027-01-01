#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <filesystem>
#include <map>
#include <memory>

namespace yqlora {

class CookedFormats;
class ImportCache;
class Package;
struct PackageFile;

// Файл проекта, каким его видели при загрузке: по отметке кэш ресурсов
// замечает, что файл изменился, появился или пропал.
struct FileStamp {
    bool existed = false;
    platform::FileVersion version{};

    bool operator==(const FileStamp&) const = default;
};

// Отметка файла на диске по полному пути.
YQLORA_API FileStamp diskStampOf(const std::filesystem::path& file);

// Откуда кэш ресурсов берёт файлы проекта: из папки проекта через кэш
// импорта (редактор, проигрыватель с --project) или из пакета собранной
// игры. Загрузчики и всё, что над кэшем, от источника не зависят.
class YQLORA_API ResourceSource {
public:
    virtual ~ResourceSource() = default;

    // Файл по пути от папки проекта. Главный поток.
    virtual FileStamp stamp(const std::filesystem::path& file) const = 0;

    // Ресурсы файла request.relative загрузчиком его расширения; байты
    // файла в request добавляет источник. Из любого потока (загрузка в
    // фоне): источник не читает того, что меняет главный поток.
    virtual LoadResult load(const ResourceLoader& loader, LoadRequest request) const = 0;
};

// Файлы в папке проекта, подготовленное - в кэше импорта.
class YQLORA_API ProjectFolderSource final : public ResourceSource {
public:
    ProjectFolderSource(std::filesystem::path directory, std::shared_ptr<ImportCache> importCache);

    FileStamp stamp(const std::filesystem::path& file) const override;
    LoadResult load(const ResourceLoader& loader, LoadRequest request) const override;

private:
    std::filesystem::path m_directory;
    std::shared_ptr<ImportCache> m_importCache;
};

// Файлы в пакете игры (Project::package): подготовленные читаются в
// двоичной форме без загрузчика, остальные - загрузчиком из байтов записи.
// Пакет не меняется, поэтому отметки файлов постоянны.
class YQLORA_API PackageSource final : public ResourceSource {
public:
    PackageSource(std::shared_ptr<const Package> package, const CookedFormats& formats);

    FileStamp stamp(const std::filesystem::path& file) const override;
    LoadResult load(const ResourceLoader& loader, LoadRequest request) const override;

private:
    std::shared_ptr<const Package> m_package;
    const CookedFormats& m_formats;
    // Файлы пакета по путям: источник не ходит в базу ресурсов проекта.
    std::map<std::filesystem::path, const PackageFile*> m_byPath;
};

} // namespace yqlora
