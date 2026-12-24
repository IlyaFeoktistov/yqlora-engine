#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/platform/MappedFile.hpp"
#include "yqlora/resource/ByteStream.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/resource/ResourceMeta.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Пакет игры (<игра>.ypak): все её ресурсы одним файлом. В начале -
// заголовок, за ним записи файлов, в конце - оглавление. Пакет
// отображается в память, запись читается, когда к ней обращаются.
inline constexpr std::string_view kPackageExtension = ".ypak";

// Как файл лежит в пакете.
enum class PackageStorage : std::uint8_t {
    // Ресурсы файла в двоичной форме (writeCookedResources) с ключами
    // вложенных: игра не разбирает исходник.
    Cooked,
    // Сам файл, его читает загрузчик игры: у вида нет двоичной формы
    // (материал физики, тема, шрифт).
    Source,
};

// Файл проекта в пакете.
struct PackageFile {
    // Путь от папки проекта: для сообщений и имени корня модели.
    std::filesystem::path path;
    // ID файла, ID вложенных ресурсов и настройки импорта, как в его .meta:
    // игре .meta не нужны.
    ResourceMeta meta;
    PackageStorage storage = PackageStorage::Cooked;
    // Байты записи от начала пакета. packedSize меньше size - запись сжата zstd.
    std::uint64_t offset = 0;
    std::uint64_t packedSize = 0;
    std::uint64_t size = 0;
};

// Оглавление пакета: всё, кроме записей файлов.
struct PackageIndex {
    std::string projectName;
    // Настройки проекта (ProjectSettings::values).
    std::map<std::string, std::string> settings;
    std::vector<PackageFile> files;
};

// Заголовок пакета: метка, версия устройства и где оглавление.
struct PackageHeader {
    // "YPAK".
    static constexpr std::uint32_t kMagic = 0x4B415059;
    // Растёт с каждым изменением устройства пакета или оглавления (не данных
    // видов: у них свои версии в CookedFormat).
    static constexpr std::uint32_t kVersion = 1;
    static constexpr std::size_t kSize = 2 * sizeof(std::uint32_t) + 3 * sizeof(std::uint64_t);

    std::uint32_t magic = kMagic;
    std::uint32_t version = kVersion;
    std::uint64_t indexOffset = 0;
    std::uint64_t indexPackedSize = 0;
    std::uint64_t indexSize = 0;
};

// Заголовок всегда одного размера (PackageHeader::kSize байт): писатель
// пакета пишет его последним поверх места в начале.
YQLORA_API void writePackageHeader(const PackageHeader& header, ByteWriter& out);
// nullopt, если это не пакет (нет метки) или байтов меньше заголовка;
// версию проверяет тот, кто читает.
YQLORA_API std::optional<PackageHeader> readPackageHeader(ByteReader& in);

YQLORA_API void writePackageIndex(const PackageIndex& index, ByteWriter& out);
// nullopt, если оглавление испорчено.
YQLORA_API std::optional<PackageIndex> readPackageIndex(ByteReader& in);

// Байты записи: прямо из отображённого пакета, если запись не сжата, иначе
// распакованные в свой буфер.
struct PackageBytes {
    std::vector<std::uint8_t> unpacked;
    std::span<const std::uint8_t> bytes;
};

// Распаковка zstd: ровно size байт. nullopt, если packed не сжатые zstd
// данные такого размера.
YQLORA_API std::optional<std::vector<std::uint8_t>> unpackBytes(std::span<const std::uint8_t> packed, std::size_t size);

// Открытый пакет. Только читается; файл пакета нельзя менять, пока он открыт.
class YQLORA_API Package {
public:
    // nullptr и причина в error, если файла нет, это не пакет, он другой
    // версии или его оглавление испорчено.
    static std::unique_ptr<Package> open(const std::filesystem::path& file, std::string& error);

    const std::filesystem::path& file() const
    {
        return m_file;
    }

    const PackageIndex& index() const
    {
        return m_index;
    }

    // Файл с ID id (не вложенный ресурс); nullptr, если его в пакете нет.
    const PackageFile* find(ResourceId id) const;

    // Байты записи файла; nullopt, если запись испорчена.
    std::optional<PackageBytes> read(const PackageFile& file) const;

private:
    explicit Package(const std::filesystem::path& file);

    std::filesystem::path m_file;
    platform::MappedFile m_mapped;
    PackageIndex m_index;
    std::map<ResourceId, std::size_t> m_byId;
};

} // namespace yqlora
