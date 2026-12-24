#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class EngineServices;
class Project;

// Язык игры и её переводы (General > Translations, ресурсы .ytr). Текст по
// ключу ищется в переводе текущего языка, затем в английском переводе
// игры, затем среди текстов движка (tr), иначе показывается сам ключ.
// Меню настроек меняет язык здесь (Script::language()), владелец окна
// хранит выбор в папке данных пользователя.
class YQLORA_API GameLanguage {
public:
    static constexpr std::string_view kEnglish = "en";

    explicit GameLanguage(const EngineServices& services);

    // Коды языков игры: её переводов и английский, по алфавиту.
    std::vector<std::string> languages() const;

    // Выбор игрока, если такой язык у игры есть; иначе язык движка (язык
    // системы у собранной игры, язык редактора в Play), если он есть у игры;
    // иначе английский.
    std::string current() const;

    // false - такого языка у игры нет, выбор не меняется.
    bool set(std::string_view language);
    void reset();

    // Перевод key на текущем языке.
    std::string translate(std::string_view key) const;

    // Текст key только из перевода игры на language; пусто - его там нет.
    // Так меню называет язык на нём самом (ключ language.name).
    std::string translateIn(std::string_view language, std::string_view key) const;

    // Выбор игрока как есть. Читается из файла до открытия проекта, поэтому
    // не проверяется.
    const std::optional<std::string>& chosen() const
    {
        return m_chosen;
    }

    void setChosen(std::optional<std::string> language);

    // Растёт, когда меняется выбор игрока; textsRevision - ещё и когда
    // меняются переводы (другой проект, правка файла .ytr).
    std::uint64_t revision() const
    {
        return m_revision;
    }

    std::uint64_t textsRevision() const;

private:
    using Texts = std::map<std::string, std::string, std::less<>>;

    // Переводы проекта по языку; пересобираются, когда меняются проект,
    // его настройки или файлы переводов.
    const std::map<std::string, Texts, std::less<>>& tables() const;

    const EngineServices& m_services;
    std::optional<std::string> m_chosen;
    std::uint64_t m_revision = 0;
    mutable std::map<std::string, Texts, std::less<>> m_tables;
    mutable const Project* m_tablesProject = nullptr;
    mutable std::uint64_t m_tablesSettingsRevision = 0;
    // Ревизии ресурсов переводов, из которых собраны таблицы.
    mutable std::vector<std::pair<ResourceId, std::uint64_t>> m_tablesSources;
    mutable std::uint64_t m_tablesBuilt = 0;
};

} // namespace yqlora
