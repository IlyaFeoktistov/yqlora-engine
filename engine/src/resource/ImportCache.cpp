#include "yqlora/resource/ImportCache.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/resource/ByteStream.hpp"
#include "yqlora/resource/CookedFormat.hpp"

#define XXH_INLINE_ALL
#include <xxhash.h>

#include <format>
#include <optional>

namespace yqlora {

namespace {

namespace fs = std::filesystem;

// "YQCK" в начале файла кэша.
constexpr std::uint32_t kMagic = 0x4B435159;
// Растёт с каждым изменением устройства файла кэша (не данных видов: у них
// свои версии в CookedFormat).
constexpr std::uint32_t kContainerVersion = 1;
// Сколько первых знаков ключа - имя подпапки: тысячи файлов не лежат в одной.
constexpr std::size_t kSubfolderLength = 2;

struct Key {
    std::uint64_t high = 0;
    std::uint64_t low = 0;

    bool operator==(const Key&) const = default;
};

std::string hexOf(const Key& key)
{
    return std::format("{:016x}{:016x}", key.high, key.low);
}

Key keyOf(const ResourceLoader& loader, const LoadRequest& request, std::string_view source)
{
    XXH3_state_t* state = XXH3_createState();
    XXH3_128bits_reset(state);
    const auto add = [&](std::string_view bytes) {
        XXH3_128bits_update(state, bytes.data(), bytes.size());
    };
    const auto addNumber = [&](std::uint32_t number) {
        XXH3_128bits_update(state, &number, sizeof(number));
    };
    addNumber(kContainerVersion);
    add(loader.kind());
    addNumber(loader.version());
    add(toUtf8(request.file.extension()));
    add(request.import.dump());
    add(source);
    const XXH128_hash_t hash = XXH3_128bits_digest(state);
    XXH3_freeState(state);

    return {hash.high64, hash.low64};
}

// Содержимое подключения: есть ли файл и хеш его байт.
struct DependencyStamp {
    bool exists = false;
    std::uint64_t hash = 0;

    bool operator==(const DependencyStamp&) const = default;
};

DependencyStamp stampOf(const fs::path& file)
{
    const auto bytes = platform::readFile(file);

    return bytes ? DependencyStamp{true, XXH3_64bits(bytes->data(), bytes->size())} : DependencyStamp{};
}

} // namespace

ImportCache::ImportCache(const CookedFormats& formats)
    : m_formats(formats)
{
}

void ImportCache::setFolders(fs::path projectDirectory, fs::path cacheFolder)
{
    m_projectDirectory = std::move(projectDirectory);
    m_folder = std::move(cacheFolder);
}

LoadResult ImportCache::load(const ResourceLoader& loader, const LoadRequest& request)
{
    const auto source = m_folder.empty() ? std::nullopt : platform::readFile(request.file);
    if (!source) {
        // Кэш выключен или файл не читается: ошибку скажет загрузчик.
        return loader.load(request);
    }
    const auto fileOf = [&](const Key& key) {
        const std::string name = hexOf(key);

        return m_folder / name.substr(0, kSubfolderLength) / (name + std::string(kCookedFileExtension));
    };
    const Key key = keyOf(loader, request, *source);
    const fs::path file = fileOf(key);

    // Путь подключения: внутри проекта - относительно него, иначе полный.
    const auto storedPath = [&](const fs::path& dependency) {
        const fs::path relative = dependency.lexically_relative(m_projectDirectory);
        const bool inside = !relative.empty() && *relative.begin() != "..";

        return std::pair{inside, toGenericUtf8(inside ? relative : dependency)};
    };
    const auto fullPath = [&](bool inside, const std::string& stored) {
        return inside ? m_projectDirectory / fromUtf8(stored) : fromUtf8(stored);
    };

    if (const auto bytes = platform::readFile(file)) {
        ByteReader in(std::span(reinterpret_cast<const std::uint8_t*>(bytes->data()), bytes->size()));
        LoadResult cached;
        bool valid = in.read<std::uint32_t>() == kMagic && in.read<std::uint32_t>() == kContainerVersion
                     && in.read<Key>() == key;
        if (valid) {
            cached.importUpdate = in.readJson();
            const std::size_t dependencies = in.readSize();
            for (std::size_t i = 0; i < dependencies && valid && !in.failed(); ++i) {
                const bool inside = in.read<bool>();
                const fs::path dependency = fullPath(inside, in.readString());
                DependencyStamp stamp;
                stamp.exists = in.read<bool>();
                stamp.hash = in.read<std::uint64_t>();
                valid = stampOf(dependency) == stamp;
                cached.dependencies.push_back(dependency);
            }
        }
        if (valid) {
            const std::size_t resources = in.readSize();
            for (std::size_t i = 0; i < resources && valid && !in.failed(); ++i) {
                LoadedResource resource;
                resource.key = in.readString();
                const std::string kind = in.readString();
                const auto version = in.read<std::uint32_t>();
                const CookedFormat* format = m_formats.find(kind);
                valid = format && format->version == version;
                const std::size_t links = in.readSize();
                for (std::size_t j = 0; j < links && !in.failed(); ++j) {
                    std::string linkKey = in.readString();
                    resource.links.push_back({std::move(linkKey), in.readString()});
                }
                const auto data = in.readArray<std::uint8_t>();
                if (valid && !in.failed()) {
                    ByteReader dataIn(data);
                    resource.kind = format->kind;
                    resource.data = format->read(dataIn);
                    valid = resource.data != nullptr;
                }
                cached.resources.push_back(std::move(resource));
            }
        }
        if (valid && in.finished()) {
            ++m_hits;

            return cached;
        }
        log::info("Import cache: '{}' is stale or damaged, cooking again", toGenericUtf8(request.relative));
    }

    LoadResult result = loader.load(request);
    ++m_cooked;
    if (!result.error.empty()) {
        return result;
    }
    // Заголовок с ключом - отдельно: то же содержимое пишется под двумя ключами.
    ByteWriter out;
    out.writeJson(result.importUpdate);
    out.writeSize(result.dependencies.size());
    for (const fs::path& dependency : result.dependencies) {
        const auto [inside, stored] = storedPath(dependency);
        out.write(inside);
        out.writeString(stored);
        const DependencyStamp stamp = stampOf(dependency);
        out.write(stamp.exists);
        out.write(stamp.hash);
    }
    out.writeSize(result.resources.size());
    for (const LoadedResource& resource : result.resources) {
        const CookedFormat* format = m_formats.find(resource.kind);
        if (!format) {
            // У вида нет двоичной формы: файл читается из исходника каждый раз.
            return result;
        }
        out.writeString(resource.key);
        out.writeString(resource.kind);
        out.write(format->version);
        out.writeSize(resource.links.size());
        for (const NestedLink& link : resource.links) {
            out.writeString(link.key);
            out.writeString(link.field);
        }
        ByteWriter data;
        format->write(resource.data.get(), data);
        out.writeArray(std::span<const std::uint8_t>(data.bytes()));
    }
    const std::vector<std::uint8_t> body = out.take();
    const auto store = [&](const Key& stored) {
        ByteWriter header;
        header.write(kMagic);
        header.write(kContainerVersion);
        header.write(stored);
        std::vector<std::uint8_t> bytes = header.take();
        bytes.insert(bytes.end(), body.begin(), body.end());
        const fs::path target = fileOf(stored);
        if (!platform::writeFileAtomically(
                target,
                std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
            )) {
            log::warn("Import cache: cannot write '{}'", toUtf8(target));
        }
    };
    store(key);
    // Загрузчик дописал в настройки импорта то, что узнал (версию профиля
    // шейдера): со следующего раза ключ считается от них, и тот же результат
    // лежит и под этим ключом, иначе второй запуск снова готовил бы файл.
    LoadRequest updated = request;
    updated.import.update(result.importUpdate);
    if (updated.import != request.import) {
        store(keyOf(loader, updated, *source));
    }

    return result;
}

} // namespace yqlora
