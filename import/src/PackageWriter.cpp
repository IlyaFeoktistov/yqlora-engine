#include "yqlora/import/PackageWriter.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/resource/ByteStream.hpp"

#include <zstd.h>

#include <algorithm>
#include <optional>
#include <vector>

namespace yqlora {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kTemporarySuffix = ".tmp";
// Уровень zstd: заметно меньше пакет, чем у уровня по умолчанию (3), при
// сборке в десятки мегабайт в секунду. Распаковка от уровня не зависит.
constexpr int kCompressionLevel = 9;

// Сжатые zstd байты с контрольной суммой: порча записи видна при распаковке.
std::optional<std::vector<std::uint8_t>> compress(std::span<const std::uint8_t> bytes)
{
    ZSTD_CCtx* context = ZSTD_createCCtx();
    ZSTD_CCtx_setParameter(context, ZSTD_c_compressionLevel, kCompressionLevel);
    ZSTD_CCtx_setParameter(context, ZSTD_c_checksumFlag, 1);
    std::vector<std::uint8_t> packed(ZSTD_compressBound(bytes.size()));
    const std::size_t size = ZSTD_compress2(context, packed.data(), packed.size(), bytes.data(), bytes.size());
    ZSTD_freeCCtx(context);
    if (ZSTD_isError(size)) {
        return std::nullopt;
    }
    packed.resize(size);

    return packed;
}

} // namespace

PackageWriter::PackageWriter(fs::path file)
    : m_file(std::move(file))
{
    m_temporary = m_file;
    m_temporary += kTemporarySuffix;
    std::error_code ec;
    if (m_file.has_parent_path()) {
        fs::create_directories(m_file.parent_path(), ec);
    }
    m_out.open(m_temporary, std::ios::binary | std::ios::trunc);
    if (!m_out) {
        fail("cannot write '" + toUtf8(m_temporary) + "'");

        return;
    }
    // Место заголовка: он пишется последним, когда известно оглавление.
    const std::vector<char> header(PackageHeader::kSize);
    m_out.write(header.data(), static_cast<std::streamsize>(header.size()));
    m_offset = PackageHeader::kSize;
}

PackageWriter::~PackageWriter()
{
    if (!m_finished) {
        m_out.close();
        std::error_code ec;
        fs::remove(m_temporary, ec);
    }
}

bool PackageWriter::fail(std::string error)
{
    if (m_error.empty()) {
        m_error = std::move(error);
    }

    return false;
}

bool PackageWriter::add(PackageFile file, std::span<const std::uint8_t> bytes)
{
    if (!m_error.empty()) {
        return false;
    }
    const bool taken = std::ranges::any_of(m_index.files, [&](const PackageFile& known) {
        return known.meta.id == file.meta.id;
    });
    if (taken) {
        return fail("'" + toGenericUtf8(file.path) + "' is already in the package");
    }
    // Сжатая запись не короче исходной - лежит как есть.
    const auto packed = compress(bytes);
    const bool shorter = packed && packed->size() < bytes.size();
    const std::span<const std::uint8_t> stored = shorter ? std::span<const std::uint8_t>(*packed) : bytes;
    m_out.write(reinterpret_cast<const char*>(stored.data()), static_cast<std::streamsize>(stored.size()));
    if (!m_out) {
        return fail("cannot write '" + toUtf8(m_temporary) + "'");
    }
    file.offset = m_offset;
    file.packedSize = stored.size();
    file.size = bytes.size();
    m_offset += stored.size();
    m_index.files.push_back(std::move(file));

    return true;
}

bool PackageWriter::finish(std::string projectName, ProjectSettings::Values settings)
{
    if (!m_error.empty()) {
        return false;
    }
    m_index.projectName = std::move(projectName);
    m_index.settings = std::move(settings);
    ByteWriter index;
    writePackageIndex(m_index, index);
    // Оглавление сжимается всегда: читатель берёт его размер из кадра zstd.
    const auto packed = compress(index.bytes());
    if (!packed) {
        return fail("cannot compress the package index");
    }
    m_out.write(reinterpret_cast<const char*>(packed->data()), static_cast<std::streamsize>(packed->size()));

    PackageHeader header;
    header.indexOffset = m_offset;
    header.indexPackedSize = packed->size();
    header.indexSize = index.bytes().size();
    ByteWriter headerBytes;
    writePackageHeader(header, headerBytes);
    m_out.seekp(0);
    m_out.write(reinterpret_cast<const char*>(headerBytes.bytes().data()), PackageHeader::kSize);
    m_out.close();
    if (!m_out) {
        return fail("cannot write '" + toUtf8(m_temporary) + "'");
    }
    std::error_code ec;
    fs::rename(m_temporary, m_file, ec);
    if (ec) {
        return fail("cannot replace '" + toUtf8(m_file) + "': " + ec.message());
    }
    m_finished = true;

    return true;
}

} // namespace yqlora
