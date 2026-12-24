#include "yqlora/platform/MappedFile.hpp"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace yqlora::platform {

#if defined(_WIN32)

MappedFile::MappedFile(const std::filesystem::path& file)
{
    HANDLE handle = CreateFileW(
        file.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (handle == INVALID_HANDLE_VALUE) {
        m_error = "cannot open the file (error " + std::to_string(GetLastError()) + ")";

        return;
    }
    m_file = handle;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(handle, &size)) {
        m_error = "cannot read the file size (error " + std::to_string(GetLastError()) + ")";

        return;
    }
    m_size = static_cast<std::size_t>(size.QuadPart);
    m_opened = true;
    // Пустой файл Windows не отображает: байтов просто нет.
    if (m_size == 0) {
        return;
    }
    m_mapping = CreateFileMappingW(handle, nullptr, PAGE_READONLY, 0, 0, nullptr);
    const void* view = m_mapping ? MapViewOfFile(m_mapping, FILE_MAP_READ, 0, 0, 0) : nullptr;
    if (!view) {
        m_error = "cannot map the file (error " + std::to_string(GetLastError()) + ")";
        m_opened = false;
        m_size = 0;

        return;
    }
    m_data = static_cast<const std::uint8_t*>(view);
}

MappedFile::~MappedFile()
{
    if (m_data) {
        UnmapViewOfFile(m_data);
    }
    if (m_mapping) {
        CloseHandle(m_mapping);
    }
    if (m_file) {
        CloseHandle(m_file);
    }
}

#else

MappedFile::MappedFile(const std::filesystem::path& file)
{
    const int descriptor = open(file.c_str(), O_RDONLY | O_CLOEXEC);
    if (descriptor < 0) {
        m_error = std::string("cannot open the file: ") + std::strerror(errno);

        return;
    }
    struct stat status{};
    if (fstat(descriptor, &status) != 0) {
        m_error = std::string("cannot read the file size: ") + std::strerror(errno);
        close(descriptor);

        return;
    }
    m_size = static_cast<std::size_t>(status.st_size);
    m_opened = true;
    // mmap пустого файла - ошибка: байтов просто нет.
    if (m_size != 0) {
        void* view = mmap(nullptr, m_size, PROT_READ, MAP_PRIVATE, descriptor, 0);
        if (view == MAP_FAILED) {
            m_error = std::string("cannot map the file: ") + std::strerror(errno);
            m_opened = false;
            m_size = 0;
        } else {
            m_data = static_cast<const std::uint8_t*>(view);
        }
    }
    // Отображение держит файл само.
    close(descriptor);
}

MappedFile::~MappedFile()
{
    if (m_data) {
        munmap(const_cast<std::uint8_t*>(m_data), m_size);
    }
}

#endif

} // namespace yqlora::platform
