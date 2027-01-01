#include "yqlora/platform/Files.hpp"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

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

std::optional<FileVersion> fileVersion(const std::filesystem::path& file)
{
#if defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &data)
        || (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return std::nullopt;
    }
    const auto high = [](DWORD high, DWORD low) {
        return (static_cast<std::uint64_t>(high) << 32U) | low;
    };

    return FileVersion{
        .writeTime = static_cast<std::int64_t>(
            high(data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime)
        ),
        .size = high(data.nFileSizeHigh, data.nFileSizeLow),
    };
#else
    struct stat info{};
    if (stat(file.c_str(), &info) != 0 || !S_ISREG(info.st_mode)) {
        return std::nullopt;
    }
    constexpr std::int64_t kNanosecondsPerSecond = 1'000'000'000;

    return FileVersion{
        .writeTime = static_cast<std::int64_t>(info.st_mtim.tv_sec) * kNanosecondsPerSecond + info.st_mtim.tv_nsec,
        .size = static_cast<std::uintmax_t>(info.st_size),
    };
#endif
}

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
