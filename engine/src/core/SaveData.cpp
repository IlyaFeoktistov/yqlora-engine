#include "yqlora/core/SaveData.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/reflection/PropertyJson.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr std::size_t kMaxSlotLength = 64;
constexpr int kSaveJsonIndent = 2;

bool slotLetter(char letter)
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9')
           || letter == '_' || letter == '-';
}

} // namespace

bool SaveData::validSlot(std::string_view slot)
{
    return !slot.empty() && slot.size() <= kMaxSlotLength && std::ranges::all_of(slot, slotLetter);
}

std::filesystem::path SaveData::fileOf(std::string_view slot) const
{
    if (!validSlot(slot)) {
        log::error("SaveData: '{}' is not a slot name (latin letters, digits, '_' and '-')", slot);

        return {};
    }
    if (m_folder.empty()) {
        log::error("SaveData: no folder for saves");

        return {};
    }
    std::string name(slot);
    name += kSaveFileExtension;

    return m_folder / name;
}

bool SaveData::writeText(std::string_view slot, std::string_view text)
{
    const auto file = fileOf(slot);
    if (file.empty()) {
        return false;
    }
    if (!platform::writeFileAtomically(file, text)) {
        log::error("SaveData: cannot write '{}'", toUtf8(file));

        return false;
    }

    return true;
}

std::optional<std::string> SaveData::readText(std::string_view slot) const
{
    const auto file = fileOf(slot);

    return file.empty() ? std::nullopt : platform::readFile(file);
}

bool SaveData::exists(std::string_view slot) const
{
    // Без сообщений в лог: "нет такого слота" - обычный ответ.
    if (!validSlot(slot) || m_folder.empty()) {
        return false;
    }
    std::error_code ec;

    return std::filesystem::is_regular_file(fileOf(slot), ec);
}

bool SaveData::remove(std::string_view slot)
{
    const auto file = fileOf(slot);
    std::error_code ec;

    return !file.empty() && std::filesystem::remove(file, ec);
}

std::vector<std::string> SaveData::slots() const
{
    std::vector<std::string> result;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(m_folder, ec)) {
        const auto& path = entry.path();
        const std::string name = toUtf8(path.stem());
        if (entry.is_regular_file(ec) && toUtf8(path.extension()) == kSaveFileExtension && validSlot(name)) {
            result.push_back(name);
        }
    }
    std::ranges::sort(result);

    return result;
}

bool SaveData::writeRecord(std::string_view slot, const Property& record, const RecordValue& value)
{
    return writeText(slot, valueToJson(record, value).dump(kSaveJsonIndent) + '\n');
}

std::optional<RecordValue> SaveData::readRecord(std::string_view slot, const Property& record) const
{
    const auto text = readText(slot);
    if (!text) {
        return std::nullopt;
    }
    const auto json = nlohmann::json::parse(*text, nullptr, /*allow_exceptions=*/false);
    const auto value = json.is_object() ? valueFromJson(json, record) : std::nullopt;
    if (!value) {
        log::error("SaveData: slot '{}' is not a save of this record", slot);

        return std::nullopt;
    }

    return std::get<RecordValue>(*value);
}

} // namespace yqlora
