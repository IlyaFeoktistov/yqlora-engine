#include "yqlora/project/ProjectSettings.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace yqlora {

namespace {

// Значения свойств лежат отдельно от версии формата: имя свойства не
// столкнётся с ключом версии.
constexpr const char* kValuesKey = "values";

// Версия 2: модуль игры (разделы Scripts и Build) компилируется по галочкам
// compiler, а не конфигурацией Debug или Release. Оптимизация теперь
// включена и в бывшем Debug: отладочные сведения и проверки остаются.
void compilerOptionsFromConfiguration(nlohmann::json& document)
{
    constexpr const char* kConfiguration = "configuration";
    constexpr const char* kDebug = "Debug";
    const auto values = document.find(kValuesKey);
    if (values == document.end() || !values->is_object()) {
        return;
    }
    const auto configuration = values->find(kConfiguration);
    if (configuration == values->end()) {
        return;
    }
    const bool debug = configuration->is_string() && configuration->get<std::string>() == kDebug;
    (*values)["compiler"] = {
        {"optimize", true},
        {"debugInfo", debug},
        {"assertions", debug},
        {"compilerFlags", ""},
    };
    values->erase(configuration);
}

// Формат файла раздела. Растёт вместе с форматом проекта (см. Project::formatVersion).
constexpr int kFirstFormatVersion = 1;
constexpr std::array<Migration, 1> kMigrations{compilerOptionsFromConfiguration};
constexpr FileFormat kFormat{"Project settings", kFirstFormatVersion, kMigrations};

} // namespace

void ProjectSettings::load(const TypeRegistry& registry, const std::filesystem::path& projectDirectory)
{
    m_directory = projectDirectory / directoryName();
    loadSections(registry, [this](const std::string& settingsFile) -> std::optional<std::string> {
        const std::filesystem::path path = file(settingsFile);
        if (!std::filesystem::exists(path)) {
            return std::nullopt;
        }
        const auto json = readJsonFile(path);
        if (!json || !json->is_object()
            || kFormat.compatibility(FileFormat::versionOf(*json)) != FormatCompatibility::Current) {
            log::warn("Project settings '{}' are not read, using defaults", toUtf8(path));

            return std::nullopt;
        }
        const auto values = json->find(kValuesKey);

        return values != json->end() ? std::optional(values->dump()) : std::nullopt;
    });
}

void ProjectSettings::load(const TypeRegistry& registry, const Values& values)
{
    m_directory.clear();
    loadSections(registry, [&](const std::string& settingsFile) -> std::optional<std::string> {
        const auto found = values.find(settingsFile);

        return found != values.end() ? std::optional(found->second) : std::nullopt;
    });
}

ProjectSettings::Values ProjectSettings::values() const
{
    Values values;
    for (const auto& section : m_sections) {
        if (const TypeInfo* type = m_registry->find(section->typeName())) {
            values[type->settingsFile()] = valuesText(*section);
        }
    }

    return values;
}

void ProjectSettings::loadSections(const TypeRegistry& registry, const ValuesSource& source)
{
    m_registry = &registry;
    m_sections.clear();
    m_saved.clear();

    for (const auto& type : registry.types()) {
        if (type->kind() != TypeKind::Settings) {
            continue;
        }
        auto section = type->createSettings();
        if (!section) {
            continue;
        }
        if (const auto text = source(type->settingsFile())) {
            const auto values = parseJson(*text);
            if (values) {
                propertiesFromJson(registry, *type, *section, *values);
            } else {
                log::warn("Project settings '{}' are not read, using defaults", type->settingsFile());
            }
        }
        m_saved.push_back(valuesText(*section));
        m_sections.push_back(std::move(section));
    }
}

bool ProjectSettings::save(const SettingsSection& section)
{
    ++m_revision;
    const TypeInfo* type = m_registry ? m_registry->find(section.typeName()) : nullptr;
    // Настройки собранной игры (из пакета) файлов не имеют.
    if (!type || m_directory.empty()) {
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(m_directory, ec);
    nlohmann::json json;
    kFormat.stamp(json);
    json[kValuesKey] = propertiesToJson(*m_registry, *type, section);
    if (!writeJsonFile(file(section), json)) {
        return false;
    }
    const auto it = std::ranges::find(m_sections, &section, &std::unique_ptr<SettingsSection>::get);
    if (it != m_sections.end()) {
        m_saved[static_cast<std::size_t>(it - m_sections.begin())] = json[kValuesKey].dump();
    }

    return true;
}

bool ProjectSettings::modified(const SettingsSection& section) const
{
    const auto it = std::ranges::find(m_sections, &section, &std::unique_ptr<SettingsSection>::get);

    return it != m_sections.end() && m_saved[static_cast<std::size_t>(it - m_sections.begin())] != valuesText(section);
}

bool ProjectSettings::modified() const
{
    return std::ranges::any_of(m_sections, [this](const auto& section) {
        return modified(*section);
    });
}

bool ProjectSettings::saveModified()
{
    bool saved = true;
    for (const auto& section : m_sections) {
        if (modified(*section)) {
            saved = save(*section) && saved;
        }
    }

    return saved;
}

bool ProjectSettings::upgradeFiles(const std::filesystem::path& projectDirectory)
{
    std::vector<std::pair<std::filesystem::path, nlohmann::json>> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(projectDirectory / directoryName(), ec)) {
        if (!entry.is_regular_file(ec) || entry.path().extension() != fileExtension()) {
            continue;
        }
        auto json = readJsonFile(entry.path());
        if (!json || !json->is_object() || !kFormat.migrate(*json)) {
            log::error("Project upgrade: settings '{}' are not read, nothing is changed", toUtf8(entry.path()));

            return false;
        }
        files.emplace_back(entry.path(), std::move(*json));
    }
    for (const auto& [path, json] : files) {
        if (!writeJsonFile(path, json)) {
            log::error("Project upgrade: cannot write settings '{}'", toUtf8(path));

            return false;
        }
    }

    return true;
}

SettingsSection* ProjectSettings::find(std::string_view typeName)
{
    const auto it = std::ranges::find(m_sections, typeName, &SettingsSection::typeName);

    return it != m_sections.end() ? it->get() : nullptr;
}

const SettingsSection* ProjectSettings::find(std::string_view typeName) const
{
    const auto it = std::ranges::find(m_sections, typeName, &SettingsSection::typeName);

    return it != m_sections.end() ? it->get() : nullptr;
}

std::string ProjectSettings::valuesText(const SettingsSection& section) const
{
    const TypeInfo* type = m_registry->find(section.typeName());

    return type ? propertiesToJson(*m_registry, *type, section).dump() : std::string();
}

std::filesystem::path ProjectSettings::file(const SettingsSection& section) const
{
    return file(m_registry->find(section.typeName())->settingsFile());
}

std::filesystem::path ProjectSettings::file(const std::string& settingsFile) const
{
    return m_directory / fromUtf8(settingsFile + std::string(fileExtension()));
}

} // namespace yqlora
