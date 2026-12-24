#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <cstddef>
#include <filesystem>

namespace yqlora {

class CookedFormats;

// Имя папки кэша импорта в папке сборки проекта (.build/cache).
inline constexpr std::string_view kImportCacheFolder = "cache";
// Расширение файла подготовленного в кэше импорта.
inline constexpr std::string_view kCookedFileExtension = ".ycook";

// Кэш импорта: каждый файл проекта переводится в форму для игры один раз,
// результат лежит в папке кэша по ключу - хешу содержимого файла, его
// настроек импорта и версии загрузчика. Подключения (шейдера) записаны со
// своими хешами: изменилось любое - файл готовится заново. Так большая
// модель или текстура разбирается один раз, а не при каждом запуске, и
// сборка игры берёт те же результаты.
//
// Кэшируется только файл, у всех ресурсов которого есть двоичная форма
// (CookedFormats); остальные читаются загрузчиком каждый раз. Испорченный
// или старый файл кэша - промах, а не ошибка: файл готовится заново.
// TODO: файлы кэша от прежних версий исходников не удаляются и копятся;
// очистку кэша сделать вместе со сборкой из редактора (B.5).
class YQLORA_API ImportCache {
public:
    explicit ImportCache(const CookedFormats& formats);

    // Папка проекта (пути подключений в нём пишутся относительно неё) и
    // папка кэша; пустая папка кэша - кэш выключен.
    void setFolders(std::filesystem::path projectDirectory, std::filesystem::path cacheFolder);

    // Результат loader для request (с содержимым файла): из кэша, а если
    // его там нет - от загрузчика, и тогда он записывается в кэш.
    LoadResult load(const ResourceLoader& loader, const LoadRequest& request);

    // Сколько файлов взято из кэша и сколько подготовлено загрузчиком.
    std::size_t hits() const
    {
        return m_hits;
    }

    std::size_t cooked() const
    {
        return m_cooked;
    }

private:
    const CookedFormats& m_formats;
    std::filesystem::path m_projectDirectory;
    std::filesystem::path m_folder;
    std::size_t m_hits = 0;
    std::size_t m_cooked = 0;
};

} // namespace yqlora
