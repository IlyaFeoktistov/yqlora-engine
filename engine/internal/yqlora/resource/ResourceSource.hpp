#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <filesystem>

namespace yqlora {

class CookedFormats;
class ImportCache;
class Project;

// Файл проекта, каким его видели при загрузке: по отметке кэш ресурсов
// замечает, что файл изменился, появился или пропал.
struct FileStamp {
    bool existed = false;
    std::filesystem::file_time_type time{};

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

    // Файл по пути от папки проекта.
    virtual FileStamp stamp(const std::filesystem::path& file) const = 0;

    // Ресурсы файла request.relative загрузчиком его расширения; байты
    // файла в request добавляет источник.
    virtual LoadResult load(const ResourceLoader& loader, LoadRequest request) = 0;
};

// Файлы в папке проекта, подготовленное - в кэше импорта.
class YQLORA_API ProjectFolderSource final : public ResourceSource {
public:
    ProjectFolderSource(const Project& project, ImportCache& importCache);

    FileStamp stamp(const std::filesystem::path& file) const override;
    LoadResult load(const ResourceLoader& loader, LoadRequest request) override;

private:
    const Project& m_project;
    ImportCache& m_importCache;
};

// Файлы в пакете игры (Project::package): подготовленные читаются в
// двоичной форме без загрузчика, остальные - загрузчиком из байтов записи.
// Пакет не меняется, поэтому отметки файлов постоянны.
class YQLORA_API PackageSource final : public ResourceSource {
public:
    PackageSource(const Project& project, const CookedFormats& formats);

    FileStamp stamp(const std::filesystem::path& file) const override;
    LoadResult load(const ResourceLoader& loader, LoadRequest request) override;

private:
    const Project& m_project;
    const CookedFormats& m_formats;
};

} // namespace yqlora
