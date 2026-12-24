#include "yqlora/particles/ParticleEffectFile.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/reflection/PropertyJson.hpp"

#include <array>
#include <set>
#include <utility>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstParticleEffectVersion = 1;
constexpr std::array<Migration, 0> kParticleEffectMigrations{};
constexpr FileFormat kParticleEffectFormat{"ParticleEffect", kFirstParticleEffectVersion, kParticleEffectMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kParticleEffectFileExtension};
constexpr const char* kModulesKey = "modules";
constexpr const char* kTypeKey = "type";
constexpr const char* kEnabledKey = "enabled";

// Модуль из элемента списка; nullopt и текст в error, если он не модуль.
std::optional<ParticleModule> moduleFromJson(const Json& item, std::set<std::string>& unknownTypes, std::string& error)
{
    const auto type = item.is_object() ? item.find(kTypeKey) : item.end();
    if (!item.is_object() || type == item.end() || !type->is_string()) {
        error = "a module has no type";

        return std::nullopt;
    }
    ParticleModule module;
    module.type = type->get<std::string>();
    const ParticleModuleType* known = findParticleModuleType(module.type);
    if (!known) {
        if (unknownTypes.insert(module.type).second) {
            log::warn("Particle module type '{}' is unknown: kept in the file, skipped", module.type);
        }
        module.unknownSource = item.dump();

        return module;
    }
    if (const auto enabled = item.find(kEnabledKey); enabled != item.end()) {
        if (!enabled->is_boolean()) {
            error = "'enabled' of the module '" + module.type + "' is not true or false";

            return std::nullopt;
        }
        module.enabled = enabled->get<bool>();
    }
    auto fields = valueFromJson(item, *known->fields);
    if (!fields) {
        error = "a field of the module '" + module.type + "' has a wrong value";

        return std::nullopt;
    }
    module.fields = std::get<RecordValue>(std::move(*fields));

    return module;
}

Json moduleToJson(const ParticleModule& module)
{
    const ParticleModuleType* known = findParticleModuleType(module.type);
    if (!known || !module.unknownSource.empty()) {
        Json source = Json::parse(module.unknownSource, nullptr, false);

        return source.is_discarded() ? Json{{kTypeKey, module.type}} : source;
    }
    Json item = valueToJson(*known->fields, module.fields);
    item[kTypeKey] = module.type;
    item[kEnabledKey] = module.enabled;

    return item;
}

} // namespace

std::optional<ParticleEffectData> particleEffectFromJson(const Json& document, std::string& error)
{
    if (!document.is_object()) {
        error = "not a JSON object";

        return std::nullopt;
    }
    Json migrated = document;
    if (!kParticleEffectFormat.migrate(migrated)) {
        error = "the format version is not supported";

        return std::nullopt;
    }
    auto effect = recordFromJson<ParticleEffectData>(migrated);
    if (!effect) {
        error = "a field has a wrong value";

        return std::nullopt;
    }
    if (const auto modules = migrated.find(kModulesKey); modules != migrated.end()) {
        if (!modules->is_array()) {
            error = "modules are not a list";

            return std::nullopt;
        }
        std::set<std::string> unknownTypes;
        for (const Json& item : *modules) {
            auto module = moduleFromJson(item, unknownTypes, error);
            if (!module) {
                return std::nullopt;
            }
            effect->modules.push_back(std::move(*module));
        }
    }

    return sanitized(std::move(*effect));
}

Json particleEffectToJson(const ParticleEffectData& effect)
{
    Json document = recordToJson(effect);
    Json modules = Json::array();
    for (const ParticleModule& module : effect.modules) {
        modules.push_back(moduleToJson(module));
    }
    document[kModulesKey] = std::move(modules);
    kParticleEffectFormat.stamp(document);

    return document;
}

bool writeParticleEffectFile(const std::filesystem::path& file, const ParticleEffectData& effect)
{
    return writeJsonFile(file, particleEffectToJson(effect));
}

std::span<const std::string_view> ParticleEffectLoader::extensions() const
{
    return kExtensions;
}

std::string_view ParticleEffectLoader::kind() const
{
    return ParticleEffectData::kResourceKind;
}

LoadResult ParticleEffectLoader::load(const LoadRequest& request) const
{
    const auto json = parseJson(request.bytes);
    if (!json) {
        return loadError("the file is not readable JSON");
    }
    std::string error;
    auto effect = particleEffectFromJson(*json, error);
    if (!effect) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*effect)));

    return result;
}

} // namespace yqlora
