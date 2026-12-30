#pragma once

#include "yqlora/platform/Files.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

namespace yqlora {

// Чтение и запись JSON-файлов движка и редактора (настройки, проекты, сцены,
// .meta): одна обработка ошибок и один вид файла. Только заголовок: типы
// nlohmann наружу из библиотеки движка не выходят.

inline constexpr int kJsonIndent = 4;

// nullopt, если в тексте не JSON.
inline std::optional<nlohmann::json> parseJson(std::string_view text)
{
    nlohmann::json json = nlohmann::json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (json.is_discarded()) {
        return std::nullopt;
    }

    return json;
}

// nullopt, если файла нет или в нём не JSON.
inline std::optional<nlohmann::json> readJsonFile(const std::filesystem::path& file)
{
    const auto text = platform::readFile(file);

    return text ? parseJson(*text) : std::nullopt;
}

// Атомарно, см. platform::writeFileAtomically.
inline bool writeJsonFile(const std::filesystem::path& file, const nlohmann::json& json)
{
    return platform::writeFileAtomically(file, json.dump(kJsonIndent) + '\n');
}

// Объект document поверх объекта, который уже лежит в file: поля, которых в
// document нет (их записала версия поновее или убранное поле записи),
// остаются, кроме перечисленных в removed. Нет файла или в нём не объект -
// пишется document как есть.
inline bool updateJsonFile(
    const std::filesystem::path& file,
    const nlohmann::json& document,
    std::initializer_list<std::string_view> removed = {}
)
{
    auto existing = readJsonFile(file);
    if (!existing || !existing->is_object()) {
        return writeJsonFile(file, document);
    }
    for (const std::string_view key : removed) {
        existing->erase(std::string(key));
    }
    existing->update(document);

    return writeJsonFile(file, *existing);
}

} // namespace yqlora
