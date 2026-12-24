#pragma once

#include <yqlora/platform/Files.hpp>
#include <yqlora/resource/ResourceLoader.hpp>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <utility>

namespace yqlora::test {

// Файл загрузчиком напрямую, с содержимым в запросе, как его даёт кэш
// ресурсов; нет файла - пустое содержимое.
inline LoadResult loadFile(
    const ResourceLoader& loader,
    const std::filesystem::path& file,
    nlohmann::json import = nlohmann::json::object()
)
{
    const std::string bytes = platform::readFile(file).value_or(std::string());

    return loader.load({.file = file, .relative = file.filename(), .bytes = bytes, .import = std::move(import)});
}

} // namespace yqlora::test
