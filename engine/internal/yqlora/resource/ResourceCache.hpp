#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/resource/ResourceSource.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class CookedFormats;
class ImportCache;
class Project;
class ResourceDatabase;
class ResourceLoader;
class WorkerPool;

enum class ResourceState {
    Ready,
    // Нет файла или такого ресурса в проекте (или в файле). Ссылки остаются
    // и снова работают, когда ресурс появится.
    Missing,
    // Файл есть, но не прочитался: прежние данные под видом текущих не отдаются.
    Error,
};

// Что кэш делает с .meta, когда загружает файл.
enum class MetaPolicy {
    // Только читает: собранная игра файлов проекта не меняет. Вложенный
    // ресурс, у которого в .meta нет ID, не загружается.
    ReadOnly,
    // Импорт в редакторе: новые вложенные ресурсы получают ID, поля, которые
    // пишет загрузчик (LoadResult::importUpdate), попадают в настройки
    // импорта, и .meta записывается.
    Import,
};

struct ResourceStatus {
    ResourceState state = ResourceState::Missing;
    // Растёт при каждой загрузке и перезагрузке и никогда не повторяется,
    // даже для другого ID: по паре ID и ревизии бэкенд узнаёт свою копию.
    std::uint64_t revision = 0;
    // Причина для Missing и Error.
    std::string message;
};

// Данные ресурса и их ревизия. data - nullptr, если ресурса нет, он не
// загрузился или он другого вида.
template <typename T>
struct LoadedData {
    const T* data = nullptr;
    std::uint64_t revision = 0;

    explicit operator bool() const
    {
        return data != nullptr;
    }
};

// Загруженные ресурсы по ID: встроенные (всегда, делаются при первом
// обращении) и файлы открытого проекта. Файл читается при первом обращении
// к любому его ресурсу, загрузчиком по расширению. Данные живут до перезагрузки их файла или смены проекта:
// пользователи берут их заново каждый кадр и между кадрами указатели не
// хранят. Только из главного потока.
class YQLORA_API ResourceCache {
public:
    ResourceCache();
    ~ResourceCache();

    ResourceCache(const ResourceCache&) = delete;
    ResourceCache& operator=(const ResourceCache&) = delete;

    // Загрузчик для его расширений; прежний загрузчик тех же расширений
    // заменяется.
    void addLoader(std::unique_ptr<ResourceLoader> loader);

    // Двоичные формы видов ресурсов (кэш импорта, пакет) и ссылки на
    // вложенные ресурсы по ним.
    CookedFormats& cookedFormats()
    {
        return *m_cookedFormats;
    }

    // Подготовленные файлы проекта в .build/cache; без проекта выключен.
    const ImportCache& importCache() const
    {
        return *m_importCache;
    }

    // По умолчанию ReadOnly; редактор ставит Import.
    void setMetaPolicy(MetaPolicy policy)
    {
        m_metaPolicy = policy;
    }

    // Проект, чьи файлы читаются: из его папки через кэш импорта или, у
    // проекта из пакета игры, из пакета (ResourceSource). Ресурсы прежнего
    // проекта забываются, встроенные остаются. nullptr - проекта нет.
    // Проект изменяемый: при импорте (MetaPolicy::Import) кэш пишет его .meta.
    void setProject(Project* project);

    // Ресурсы проекта (пути, ID, вложенные); nullptr - проекта нет.
    const ResourceDatabase* database() const;

    // T - тип данных с T::kResourceKind (MeshData).
    template <typename T>
    LoadedData<T> get(ResourceId id)
    {
        const auto [data, revision] = getData(id, T::kResourceKind);

        return {static_cast<const T*>(data), revision};
    }

    template <typename T>
    const T* find(ResourceId id)
    {
        return get<T>(id).data;
    }

    // Данные с долей во владении: живут, пока их держат, и после перезагрузки
    // файла. Для тех, кто помнит, из каких данных что-то построил (экземпляр
    // префаба); остальные берут данные заново через get.
    template <typename T>
    std::shared_ptr<const T> share(ResourceId id)
    {
        return std::static_pointer_cast<const T>(shareData(id, T::kResourceKind));
    }

    // Данные ресурса любого вида и его вид: для записи в пакет игры.
    struct AnyData {
        std::string_view kind;
        std::shared_ptr<const void> data;
    };

    // Пустые, если ресурса нет или он не загрузился.
    AnyData shareAny(ResourceId id);

    // Заменяет данные загруженного ресурса id в памяти с новой ревизией:
    // правка материала в инспекторе, изменение материала из скрипта. Файл не
    // пишется, его перечитывание вернёт данные с диска. false, если ресурс
    // не загружен, другого вида или встроенный (встроенные не меняются).
    template <typename T>
    bool replace(ResourceId id, T data)
    {
        return replaceData(id, T::kResourceKind, std::make_shared<const T>(std::move(data)));
    }

    // Ресурс времени работы (меш из кода): ID из диапазона kFirstRuntimeId,
    // не попадает в проект и в файлы, живёт до removeRuntime или до конца
    // кэша, смена проекта его не трогает. Каждое изменение - новая ревизия,
    // поэтому копии на GPU и фигуры физики перестраиваются сами.
    template <typename T>
    ResourceId addRuntime(T data)
    {
        return addRuntimeData(T::kResourceKind, std::make_shared<const T>(std::move(data)));
    }

    // false, если такого ресурса времени работы нет или он другого вида.
    template <typename T>
    bool updateRuntime(ResourceId id, T data)
    {
        return isRuntimeResource(id) && replace(id, std::move(data));
    }

    // false, если такого нет. Ссылки на удалённый ничего не находят.
    bool removeRuntime(ResourceId id);

    // Растёт с каждым загруженным или изменённым ресурсом: по нему видно,
    // что с прошлого раза что-то в кэше поменялось.
    std::uint64_t lastRevision() const
    {
        return m_lastRevision;
    }

    // Вид ресурса файла по его загрузчику, файл не читается. Пусто, если
    // загрузчика для таких файлов нет.
    std::string_view kindOf(const std::filesystem::path& file) const;

    // Ресурсы файла file в порядке файла и те, которых в нём уже нет; файл
    // читается, если ещё не читался. Пусто, если файла нет в проекте.
    std::span<const ResourceId> resourcesOf(ResourceId file);

    // Виды вложенных ресурсов, которые бывают в таких файлах, по загрузчику
    // (ResourceLoader::nestedKinds); файл не читается.
    std::span<const std::string_view> nestedKindsOf(const std::filesystem::path& file) const;

    // Вид данных ресурса id; его файл читается, если ещё не читался. Пусто,
    // если ресурса нет или он не загрузился. Не пишет в лог: так проверяют,
    // жив ли вложенный ресурс из .meta.
    std::string_view loadedKind(ResourceId id);

    // nullptr, если к ресурсу ещё не обращались.
    const ResourceStatus* status(ResourceId id) const;

    // Перечитывает файл ресурса id (изменился на диске, поменяли настройки
    // импорта). Новые данные заменяют старые только после загрузки. false,
    // если файла у ресурса нет.
    bool reload(ResourceId id);

    // Загрузка в фоне. Файл file (путь от папки проекта) читается в рабочем
    // потоке: байты, кэш импорта и загрузчик. Записи кэша, ID из .meta и
    // ссылки на вложенные ставит publishLoaded в главном потоке. Файл, уже
    // загруженный или уже ждущий, не ставится второй раз; загрузчик, который
    // не threadSafe, читает файл сразу. Обращение к ресурсу, чей файл ещё в
    // пути, загружает его как обычно; пришедшее потом отбрасывается.
    void requestFile(const std::filesystem::path& file);

    // Выкладывает файлы, прочитанные в фоне. Только из главного потока,
    // каждый кадр (это делает Application до кадра). Возвращает, сколько выложено.
    std::size_t publishLoaded();

    // Файл уже прочитан (и выложен): обращения к его ресурсам ничего не грузят.
    bool isLoaded(const std::filesystem::path& file) const
    {
        return m_files.contains(file);
    }

    // Сколько файлов ещё читается в фоне.
    std::size_t loadsInFlight() const
    {
        return m_inFlight.size();
    }

    // Перечитывает загруженные файлы, которые изменились, пропали или
    // появились с последней загрузки, и файлы, чьи зависимости (подключения
    // шейдера) изменились; ресурсы, которых не было, ищутся
    // заново при следующем обращении. Возвращает число перечитанных файлов.
    std::size_t reloadChanged();

    // Перечитывает загруженные файлы, которые при загрузке читали файл
    // ресурса file (LoadResult::dependencies): текстуры шума после записи их
    // шума. В отличие от reloadChanged, не сверяет отметки времени: две
    // записи файла за один их шаг иначе выглядели бы одной. Возвращает число
    // перечитанных файлов.
    std::size_t reloadDependents(ResourceId file);

private:
    struct Entry {
        std::string_view kind;
        std::shared_ptr<const void> data;
        ResourceStatus status;
    };

    // Загруженный файл и то, каким он был при загрузке.
    struct FileEntry {
        FileStamp stamp{};
        std::vector<ResourceId> ids{};
        // Полный путь и вид каждого прочитанного кроме него файла.
        std::vector<std::pair<std::filesystem::path, FileStamp>> dependencies{};
    };

    struct Found {
        const void* data;
        std::uint64_t revision;
    };

    // Запись ресурса id; ресурса нет - запись Missing с причиной в логе. nullptr для id 0.
    const Entry* entryOf(ResourceId id);
    Found getData(ResourceId id, std::string_view kind);
    std::shared_ptr<const void> shareData(ResourceId id, std::string_view kind);
    bool replaceData(ResourceId id, std::string_view kind, std::shared_ptr<const void> data);
    ResourceId addRuntimeData(std::string_view kind, std::shared_ptr<const void> data);
    // Запись ресурса id: встроенный делается, файл читается. nullptr - ресурса нет.
    const Entry* lookup(ResourceId id);
    // Встроенный ресурс id в записи; false, если такого нет.
    bool makeBuiltin(ResourceId id);
    // Импорт: поля, которые загрузчик пишет в настройки импорта файла.
    void updateImport(ResourceId file, const nlohmann::json& update);
    // ID вложенных ресурсов по ключам; 0 - ключа нет в .meta (только при ReadOnly).
    std::vector<ResourceId> nestedIds(ResourceId file, std::span<const std::string> keys);
    // Файл, прочитанный источником, - в фоне или сейчас.
    struct ReadFile {
        std::uint64_t generation = 0;
        std::filesystem::path file;
        FileStamp stamp{};
        bool hasLoader = false;
        LoadResult result{};
    };

    // Читает файл (путь от папки проекта) и заменяет записи его ресурсов.
    void loadFile(const std::filesystem::path& file);
    // Заменяет записи ресурсов файла прочитанным read. Главный поток.
    void publishFile(ReadFile read);
    std::shared_ptr<const ResourceLoader> loaderFor(const std::filesystem::path& file) const;
    LoadRequest request(ResourceId file, const std::filesystem::path& relative) const;
    void setEntry(ResourceId id, Entry entry);

    // Загрузчики, источник и кэш импорта держит и задача в рабочем потоке:
    // смена проекта во время загрузки их не уничтожает под ней.
    std::vector<std::shared_ptr<const ResourceLoader>> m_loaders;
    std::unique_ptr<CookedFormats> m_cookedFormats;
    std::shared_ptr<ImportCache> m_importCache;
    std::shared_ptr<ResourceSource> m_source;
    // Растёт со сменой проекта: прочитанное для прежнего не выкладывается.
    std::uint64_t m_generation = 0;
    std::set<std::filesystem::path> m_inFlight;
    // Прочитанное в фоне, ждёт publishLoaded; пишут рабочие потоки.
    std::mutex m_readMutex;
    std::vector<ReadFile> m_read;

    Project* m_project = nullptr;
    MetaPolicy m_metaPolicy = MetaPolicy::ReadOnly;
    std::map<ResourceId, Entry> m_entries;
    std::map<std::filesystem::path, FileEntry> m_files;
    std::uint64_t m_lastRevision = 0;
    ResourceId m_nextRuntime = kFirstRuntimeId;
    // Создаётся при первой загрузке в фоне. Последним: потоки уходят первыми,
    // пока очередь прочитанного ещё жива.
    std::unique_ptr<WorkerPool> m_workers;
};

} // namespace yqlora
