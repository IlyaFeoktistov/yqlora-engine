#include "yqlora/i18n/GameLanguage.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/i18n/Translation.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <algorithm>

namespace yqlora {

GameLanguage::GameLanguage(const EngineServices& services)
    : m_services(services)
{
}

const std::map<std::string, GameLanguage::Texts, std::less<>>& GameLanguage::tables() const
{
    const Project* project = m_services.project();
    const std::uint64_t settingsRevision = project ? project->settings().revision() : 0;
    std::vector<std::pair<ResourceId, std::uint64_t>> sources;
    ResourceCache& resources = m_services.resources();
    if (project) {
        for (const auto& translation : generalSettingsOf(m_services).translations) {
            sources.emplace_back(translation.id, resources.get<TranslationData>(translation.id).revision);
        }
    }
    if (project == m_tablesProject && settingsRevision == m_tablesSettingsRevision && sources == m_tablesSources
        && m_tablesBuilt != 0) {
        return m_tables;
    }
    m_tables.clear();
    for (const auto& [id, revision] : sources) {
        const TranslationData* translation = resources.find<TranslationData>(id);
        if (!translation || translation->language.empty()) {
            continue;
        }
        Texts& texts = m_tables[translation->language];
        for (const TranslationEntry& entry : translation->texts) {
            texts[entry.key] = entry.text;
        }
    }
    m_tablesProject = project;
    m_tablesSettingsRevision = settingsRevision;
    m_tablesSources = std::move(sources);
    ++m_tablesBuilt;

    return m_tables;
}

std::vector<std::string> GameLanguage::languages() const
{
    std::vector<std::string> result{std::string(kEnglish)};
    for (const auto& [language, texts] : tables()) {
        if (language != kEnglish) {
            result.push_back(language);
        }
    }
    std::ranges::sort(result);

    return result;
}

std::string GameLanguage::current() const
{
    const std::vector<std::string> available = languages();
    const auto has = [&](std::string_view language) {
        return std::ranges::find(available, language) != available.end();
    };
    if (m_chosen && has(*m_chosen)) {
        return *m_chosen;
    }
    if (const std::string engine = trLanguage(); has(engine)) {
        return engine;
    }

    return std::string(kEnglish);
}

bool GameLanguage::set(std::string_view language)
{
    const std::vector<std::string> available = languages();
    if (std::ranges::find(available, language) == available.end()) {
        return false;
    }
    m_chosen = std::string(language);
    ++m_revision;

    return true;
}

void GameLanguage::reset()
{
    m_chosen.reset();
    ++m_revision;
}

void GameLanguage::setChosen(std::optional<std::string> language)
{
    m_chosen = std::move(language);
    ++m_revision;
}

std::string GameLanguage::translate(std::string_view key) const
{
    const auto& all = tables();
    for (const std::string& language : {current(), std::string(kEnglish)}) {
        if (const auto table = all.find(language); table != all.end()) {
            if (const auto text = table->second.find(key); text != table->second.end()) {
                return text->second;
            }
        }
    }

    return tr(key);
}

std::string GameLanguage::translateIn(std::string_view language, std::string_view key) const
{
    const auto& all = tables();
    const auto table = all.find(language);
    if (table == all.end()) {
        return {};
    }
    const auto text = table->second.find(key);

    return text != table->second.end() ? text->second : std::string();
}

std::uint64_t GameLanguage::textsRevision() const
{
    tables();

    return m_revision + m_tablesBuilt;
}

} // namespace yqlora
