#include "yqlora/core/PlayerChoices.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/i18n/GameLanguage.hpp"

#include <charconv>
#include <string>
#include <system_error>

namespace yqlora {

namespace {

constexpr const char* kDisplaySection = "display";
constexpr const char* kGraphicsSection = "graphics";
constexpr const char* kAudioSection = "audio";
constexpr const char* kInputSection = "input";
// Тот же ключ, что у языка движка (Settings): выбор игрока один.
constexpr const char* kLanguageKey = "language";

constexpr const char* kWidthKey = "width";
constexpr const char* kHeightKey = "height";
constexpr const char* kWindowModeKey = "windowMode";
constexpr const char* kVsyncKey = "vsync";

constexpr const char* kShadowsKey = "shadows";
constexpr const char* kShadowQualityKey = "shadowQuality";
constexpr const char* kRenderScaleKey = "renderScale";
constexpr const char* kSharpnessKey = "sharpness";

constexpr const char* kVolumesKey = "volumes";
constexpr const char* kHeadphonesKey = "headphones";
constexpr const char* kAcousticsKey = "acoustics";

const nlohmann::json* member(const nlohmann::json& json, const char* key)
{
    if (!json.is_object()) {
        return nullptr;
    }
    const auto it = json.find(key);

    return it != json.end() ? &*it : nullptr;
}

template <typename Enum>
std::optional<Enum> enumMember(const nlohmann::json& json, const char* key)
{
    const nlohmann::json* value = member(json, key);

    return value && value->is_string() ? enumFromName<Enum>(value->get<std::string>()) : std::nullopt;
}

std::optional<bool> boolMember(const nlohmann::json& json, const char* key)
{
    const nlohmann::json* value = member(json, key);

    return value && value->is_boolean() ? std::optional(value->get<bool>()) : std::nullopt;
}

std::optional<float> floatMember(const nlohmann::json& json, const char* key)
{
    const nlohmann::json* value = member(json, key);

    return value && value->is_number() ? std::optional(value->get<float>()) : std::nullopt;
}

} // namespace

nlohmann::json displayChoiceToJson(const Display& display)
{
    nlohmann::json json = nlohmann::json::object();
    if (const auto& resolution = display.chosenResolution()) {
        json[kWidthKey] = resolution->width;
        json[kHeightKey] = resolution->height;
    }
    if (const auto& mode = display.chosenWindowMode()) {
        json[kWindowModeKey] = enumName(*mode);
    }
    if (const auto& vsync = display.chosenVsync()) {
        json[kVsyncKey] = *vsync;
    }

    return json;
}

void readDisplayChoice(Display& display, const nlohmann::json& json)
{
    display.reset();
    const nlohmann::json* width = member(json, kWidthKey);
    const nlohmann::json* height = member(json, kHeightKey);
    if (width && height && width->is_number_integer() && height->is_number_integer()) {
        display.setResolution({width->get<int>(), height->get<int>()});
    }
    if (const auto mode = enumMember<WindowMode>(json, kWindowModeKey)) {
        display.setWindowMode(*mode);
    }
    if (const auto vsync = boolMember(json, kVsyncKey)) {
        display.setVsync(*vsync);
    }
}

nlohmann::json graphicsChoiceToJson(const GraphicsChoice& graphics)
{
    nlohmann::json json = nlohmann::json::object();
    if (const auto& shadows = graphics.chosenShadows()) {
        json[kShadowsKey] = *shadows;
    }
    if (const auto& quality = graphics.chosenShadowQuality()) {
        json[kShadowQualityKey] = enumName(*quality);
    }
    if (const auto& scale = graphics.chosenRenderScale()) {
        json[kRenderScaleKey] = *scale;
    }
    if (const auto& sharpness = graphics.chosenSharpness()) {
        json[kSharpnessKey] = *sharpness;
    }

    return json;
}

void readGraphicsChoice(GraphicsChoice& graphics, const nlohmann::json& json)
{
    graphics.reset();
    if (const auto shadows = boolMember(json, kShadowsKey)) {
        graphics.setShadows(*shadows);
    }
    if (const auto quality = enumMember<ShadowQuality>(json, kShadowQualityKey)) {
        graphics.setShadowQuality(*quality);
    }
    if (const auto scale = floatMember(json, kRenderScaleKey)) {
        graphics.setRenderScale(*scale);
    }
    if (const auto sharpness = floatMember(json, kSharpnessKey)) {
        graphics.setSharpness(*sharpness);
    }
}

nlohmann::json audioChoiceToJson(const AudioChoice& audio)
{
    nlohmann::json json = nlohmann::json::object();
    nlohmann::json& volumes = json[kVolumesKey] = nlohmann::json::object();
    for (const auto& [bus, volume] : audio.chosenVolumes()) {
        volumes[bus] = volume;
    }
    if (const auto& headphones = audio.chosenHeadphones()) {
        json[kHeadphonesKey] = *headphones;
    }
    if (const auto& acoustics = audio.chosenAcoustics()) {
        json[kAcousticsKey] = *acoustics;
    }

    return json;
}

void readAudioChoice(AudioChoice& audio, const nlohmann::json& json)
{
    audio.reset();
    if (const nlohmann::json* volumes = member(json, kVolumesKey); volumes && volumes->is_object()) {
        for (const auto& [bus, volume] : volumes->items()) {
            if (volume.is_number()) {
                audio.setVolume(bus, volume.get<float>());
            }
        }
    }
    if (const auto headphones = boolMember(json, kHeadphonesKey)) {
        audio.setHeadphones(*headphones);
    }
    if (const auto acoustics = boolMember(json, kAcousticsKey)) {
        audio.setAcoustics(*acoustics);
    }
}

nlohmann::json inputChoicesToJson(const InputBindings::Choices& choices)
{
    nlohmann::json json = nlohmann::json::object();
    for (const auto& [action, bindings] : choices) {
        nlohmann::json& entry = json[action];
        entry = nlohmann::json::object();
        for (const auto& [index, control] : bindings) {
            entry[std::to_string(index)] = control;
        }
    }

    return json;
}

InputBindings::Choices inputChoicesFromJson(const nlohmann::json& json)
{
    InputBindings::Choices choices;
    if (!json.is_object()) {
        return choices;
    }
    for (const auto& [action, bindings] : json.items()) {
        if (!bindings.is_object()) {
            continue;
        }
        for (const auto& [key, control] : bindings.items()) {
            std::size_t index = 0;
            const auto [end, error] = std::from_chars(key.data(), key.data() + key.size(), index);
            if (error == std::errc{} && end == key.data() + key.size() && control.is_string()) {
                choices[action][index] = control.get<std::string>();
            }
        }
    }

    return choices;
}

void readPlayerChoices(EngineServices& services, const std::filesystem::path& file)
{
    const nlohmann::json json = readJsonFile(file).value_or(nlohmann::json::object());
    const nlohmann::json none = nlohmann::json::object();
    const nlohmann::json* display = member(json, kDisplaySection);
    const nlohmann::json* graphics = member(json, kGraphicsSection);
    readDisplayChoice(services.display(), display ? *display : none);
    readGraphicsChoice(services.graphics(), graphics ? *graphics : none);
    const nlohmann::json* audio = member(json, kAudioSection);
    readAudioChoice(services.audioChoice(), audio ? *audio : none);
    const nlohmann::json* input = member(json, kInputSection);
    services.inputBindings().setChoices(inputChoicesFromJson(input ? *input : none));
    const nlohmann::json* language = member(json, kLanguageKey);
    services.language().setChosen(
        language && language->is_string() ? std::optional(language->get<std::string>()) : std::nullopt
    );
}

bool writePlayerChoices(const EngineServices& services, const std::filesystem::path& file)
{
    // Читаем файл заново: в нём язык и ключи, о которых этот код не знает.
    nlohmann::json json = readJsonFile(file).value_or(nlohmann::json::object());
    if (!json.is_object()) {
        json = nlohmann::json::object();
    }
    json[kDisplaySection] = displayChoiceToJson(services.display());
    json[kGraphicsSection] = graphicsChoiceToJson(services.graphics());
    json[kAudioSection] = audioChoiceToJson(services.audioChoice());
    json[kInputSection] = inputChoicesToJson(services.inputBindings().choices());
    if (const auto& language = services.language().chosen()) {
        json[kLanguageKey] = *language;
    }

    return writeJsonFile(file, json);
}

std::uint64_t playerChoicesRevision(const EngineServices& services)
{
    return services.display().revision() + services.graphics().revision() + services.audioChoice().revision()
           + services.inputBindings().revision() + services.language().revision();
}

} // namespace yqlora
