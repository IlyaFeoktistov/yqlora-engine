#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Папка сохранений внутри папки данных пользователя (игра) или кэша проекта
// (редактор и Play).
inline constexpr std::string_view kSavesFolderName = "saves";

// Расширение файла слота сохранения.
inline constexpr std::string_view kSaveFileExtension = ".save";

// Сохранения игры по слотам: запись (YQLORA_RECORD) или текст в своём
// формате игры. Каждый слот - файл в папке сохранений, пишется атомарно:
// прерванная запись оставляет прежнее сохранение целым.
//
//   struct Progress { int level = 1; float health = 100.0f; };
//   YQLORA_RECORD(Progress, field("level", &Progress::level), field("health", &Progress::health))
//
//   saveData().write("slot1", progress);
//   if (auto loaded = saveData().read<Progress>("slot1")) { ... }
//
// Поля записи хранятся по именам: поле, которого в сохранении нет, получает
// значение по умолчанию, лишнее пропускается, поэтому старые сохранения
// читаются после правки записи. Папка у собранной игры - в данных
// пользователя, у редактора и Play - в кэше проекта (.build/saves), так что
// проверка игры не трогает сохранения выпущенной.
class YQLORA_API SaveData {
public:
    // Пустая папка - сохранять некуда: запись возвращает false.
    void setFolder(std::filesystem::path folder)
    {
        m_folder = std::move(folder);
    }

    const std::filesystem::path& folder() const
    {
        return m_folder;
    }

    // Имя слота - латинские буквы, цифры, '_' и '-', от 1 до 64 знаков:
    // оно же имя файла на любой системе.
    static bool validSlot(std::string_view slot);

    template <Record T>
    bool write(std::string_view slot, const T& value)
    {
        return writeRecord(slot, recordProperty<T>(), PropertyStorage<T>::store(value));
    }

    // nullopt - слота нет или он не читается как T (причина в логе).
    template <Record T>
    std::optional<T> read(std::string_view slot) const
    {
        const auto value = readRecord(slot, recordProperty<T>());

        return value ? std::optional<T>(PropertyStorage<T>::load(*value)) : std::nullopt;
    }

    bool writeText(std::string_view slot, std::string_view text);
    std::optional<std::string> readText(std::string_view slot) const;

    bool exists(std::string_view slot) const;
    // false, если слота не было или его не удалось удалить.
    bool remove(std::string_view slot);
    // Имена сохранённых слотов по алфавиту.
    std::vector<std::string> slots() const;

private:
    bool writeRecord(std::string_view slot, const Property& record, const RecordValue& value);
    std::optional<RecordValue> readRecord(std::string_view slot, const Property& record) const;
    // Пустой путь, если слот неверный или папки нет (причина в логе).
    std::filesystem::path fileOf(std::string_view slot) const;

    std::filesystem::path m_folder;
};

} // namespace yqlora
