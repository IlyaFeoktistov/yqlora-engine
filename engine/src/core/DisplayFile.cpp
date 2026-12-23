#include "yqlora/core/DisplayFile.hpp"

#include <string>

namespace yqlora {

namespace {

constexpr const char* kWidthKey = "width";
constexpr const char* kHeightKey = "height";
constexpr const char* kWindowModeKey = "windowMode";
constexpr const char* kVsyncKey = "vsync";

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
    if (!json.is_object()) {
        return;
    }
    const auto width = json.find(kWidthKey);
    const auto height = json.find(kHeightKey);
    if (width != json.end() && height != json.end() && width->is_number_integer() && height->is_number_integer()) {
        display.setResolution({width->get<int>(), height->get<int>()});
    }
    if (const auto mode = json.find(kWindowModeKey); mode != json.end() && mode->is_string()) {
        if (const auto parsed = enumFromName<WindowMode>(mode->get<std::string>())) {
            display.setWindowMode(*parsed);
        }
    }
    if (const auto vsync = json.find(kVsyncKey); vsync != json.end() && vsync->is_boolean()) {
        display.setVsync(vsync->get<bool>());
    }
}

} // namespace yqlora
