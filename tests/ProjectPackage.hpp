#pragma once

#include <doctest/doctest.h>

#include <yqlora/import/PackageEntry.hpp>
#include <yqlora/import/PackageWriter.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>

#include <filesystem>
#include <string>

namespace yqlora::test {

// Пакет из всех файлов проекта, как их загружает cache (с загрузчиками
// импорта), и его настроек.
inline void writeProjectPackage(ResourceCache& cache, const Project& project, const std::filesystem::path& file)
{
    PackageWriter writer(file);
    for (const auto& [id, path] : project.resources().paths()) {
        std::string error;
        auto entry = packageEntryOf(cache, project, id, error);
        INFO(error);
        REQUIRE(entry);
        REQUIRE(writer.add(std::move(entry->file), entry->bytes));
    }
    INFO(writer.error());
    REQUIRE(writer.finish(project.name(), project.settings().values()));
}

} // namespace yqlora::test
