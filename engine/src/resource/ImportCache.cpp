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
#include <vector>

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

Key keyOf(const ResourceLoader& loader, const LoadRequest& request)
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
    add(request.bytes);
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

std::size_t removeStaleCookedFiles(const fs::path& cacheFolder, std::chrono::days lifetime)
{
    const auto oldest = fs::file_time_type::clock::now() - lifetime;
    std::vector<fs::path> stale;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(cacheFolder, ec); !ec && it != fs::recursive_directory_iterator();
         it.increment(ec)) {
        if (it->path().extension() == kCookedFileExtension && it->last_write_time(ec) < oldest) {
            stale.push_back(it->path());
        }
    }
    std::size_t removed = 0;
    for (const fs::path& file : stale) {
        removed += fs::remove(file, ec) ? 1 : 0;
    }

    return removed;
}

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
    if (m_folder.empty()) {
        return loader.load(request);
    }
    const auto fileOf = [&](const Key& key) {
        const std::string name = hexOf(key);

        return m_folder / name.substr(0, kSubfolderLength) / (name + std::string(kCookedFileExtension));
    };
    const Key key = keyOf(loader, request);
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
            auto resources = readCookedResources(m_formats, in);
            valid = resources.has_value();
            if (valid) {
                cached.resources = std::move(*resources);
            }
        }
        if (valid && in.finished()) {
            ++m_hits;
            std::error_code ec;
            fs::last_write_time(file, fs::file_time_type::clock::now(), ec);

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
    if (!writeCookedResources(m_formats, result.resources, out)) {
        // У вида нет двоичной формы: файл читается из исходника каждый раз.
        return result;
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
        if (!platform::writeSharedFileAtomically(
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
        store(keyOf(loader, updated));
    }

    return result;
}

} // namespace yqlora
