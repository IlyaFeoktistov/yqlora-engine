#pragma once

#include "yqlora/core/Export.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace yqlora::platform {

// Файл, отображённый в память только для чтения: байты читает система по
// мере обращения к ним, файл целиком в память не копируется. Файл нельзя
// менять, пока он отображён.
class YQLORA_API MappedFile {
public:
    // Не открылся - opened() false, причина в error().
    explicit MappedFile(const std::filesystem::path& file);
    ~MappedFile();

    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    bool opened() const
    {
        return m_opened;
    }

    const std::string& error() const
    {
        return m_error;
    }

    // Пусто у пустого и у не открытого файла.
    std::span<const std::uint8_t> bytes() const
    {
        return {m_data, m_size};
    }

private:
    const std::uint8_t* m_data = nullptr;
    std::size_t m_size = 0;
    bool m_opened = false;
    std::string m_error;
#if defined(_WIN32)
    void* m_file = nullptr;
    void* m_mapping = nullptr;
#endif
};

} // namespace yqlora::platform
