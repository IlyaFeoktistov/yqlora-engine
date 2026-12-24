#include "yqlora/platform/Files.hpp"

#include <atomic>
#include <cstdint>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <system_error>
#include <thread>

namespace yqlora::platform {

namespace {

constexpr std::string_view kTemporarySuffix = ".tmp";

} // namespace

std::optional<std::string> readFile(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    std::string bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (stream.bad()) {
        return std::nullopt;
    }

    return bytes;
}

namespace {

bool writeThrough(const std::filesystem::path& file, std::string_view bytes, const std::filesystem::path& temporary)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    if (file.has_parent_path()) {
        fs::create_directories(file.parent_path(), ec);
    }
    bool written = false;
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.flush();
        written = static_cast<bool>(out);
    }
    if (written) {
        fs::rename(temporary, file, ec);
        written = !ec;
    }
    if (!written) {
        fs::remove(temporary, ec);
    }

    return written;
}

} // namespace

bool writeFileAtomically(const std::filesystem::path& file, std::string_view bytes)
{
    std::filesystem::path temporary = file;
    temporary += kTemporarySuffix;

    return writeThrough(file, bytes, temporary);
}

bool writeSharedFileAtomically(const std::filesystem::path& file, std::string_view bytes)
{
    static std::atomic<std::uint64_t> counter = 0;
    std::filesystem::path temporary = file;
    temporary += std::format(
        "{}.{:x}.{}",
        kTemporarySuffix,
        std::hash<std::thread::id>{}(std::this_thread::get_id()),
        counter.fetch_add(1)
    );

    return writeThrough(file, bytes, temporary);
}

} // namespace yqlora::platform
