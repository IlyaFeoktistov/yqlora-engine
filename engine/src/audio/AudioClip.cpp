#include "yqlora/audio/AudioClip.hpp"

#include "yqlora/core/Log.hpp"

#include <string>

namespace yqlora {

namespace {

constexpr const char* kLoadModeKey = "loadMode";
constexpr const char* kForceMonoKey = "forceMono";

} // namespace

AudioClipImport audioClipImportFromJson(const nlohmann::json& import)
{
    AudioClipImport result;
    if (!import.is_object()) {
        return result;
    }
    if (const auto mode = import.find(kLoadModeKey); mode != import.end()) {
        const auto found = mode->is_string() ? enumFromName<AudioLoadMode>(mode->get<std::string>()) : std::nullopt;
        if (found) {
            result.loadMode = *found;
        } else {
            log::warn(
                "Audio import setting '{}' has an unknown value {}, using the default",
                kLoadModeKey,
                mode->dump()
            );
        }
    }
    if (const auto mono = import.find(kForceMonoKey); mono != import.end() && mono->is_boolean()) {
        result.forceMono = mono->get<bool>();
    }

    return result;
}

nlohmann::json toJson(const AudioClipImport& import)
{
    const AudioClipImport defaults;
    nlohmann::json json = nlohmann::json::object();
    if (import.loadMode != defaults.loadMode) {
        json[kLoadModeKey] = enumName(import.loadMode);
    }
    if (import.forceMono != defaults.forceMono) {
        json[kForceMonoKey] = import.forceMono;
    }

    return json;
}

} // namespace yqlora
