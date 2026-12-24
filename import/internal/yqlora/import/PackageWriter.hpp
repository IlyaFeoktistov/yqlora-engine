#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/project/ProjectSettings.hpp"
#include "yqlora/resource/Package.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>

namespace yqlora {

// Пишет пакет игры (Package.hpp) по записи за раз: записи не копятся в
// памяти. Пишется во временный файл рядом, на место встаёт в finish, поэтому
// прерванная сборка прежний пакет не портит.
class YQLORA_IMPORT_API PackageWriter {
public:
    explicit PackageWriter(std::filesystem::path file);
    // Не законченный finish пакет удаляется.
    ~PackageWriter();

    PackageWriter(const PackageWriter&) = delete;
    PackageWriter& operator=(const PackageWriter&) = delete;

    // Запись файла file (offset и размеры ставит писатель): bytes сжимаются
    // zstd, если так выходит короче. false с причиной в error(), если файл с
    // таким ID уже записан или запись не удалась.
    bool add(PackageFile file, std::span<const std::uint8_t> bytes);

    // Оглавление и заголовок, пакет встаёт на место. false с причиной в error().
    bool finish(std::string projectName, ProjectSettings::Values settings);

    const std::string& error() const
    {
        return m_error;
    }

private:
    bool fail(std::string error);

    std::filesystem::path m_file;
    std::filesystem::path m_temporary;
    std::ofstream m_out;
    PackageIndex m_index;
    std::uint64_t m_offset = 0;
    std::string m_error;
    bool m_finished = false;
};

} // namespace yqlora
