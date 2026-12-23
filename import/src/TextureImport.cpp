#include "yqlora/import/TextureImport.hpp"

#include "yqlora/core/Log.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace yqlora {

namespace {

constexpr const char* kColorSpaceKey = "colorSpace";
constexpr const char* kFilterKey = "filter";
constexpr const char* kWrapKey = "wrap";
constexpr const char* kMipmapsKey = "mipmaps";
constexpr const char* kUsageKey = "usage";
constexpr const char* kCompressKey = "compress";
// Границы разреза массивом [левая, верхняя, правая, нижняя].
constexpr const char* kSliceKey = "slice";
constexpr std::size_t kSliceSides = 4;

template <NamedEnum E>
void readEnum(const nlohmann::json& import, const char* key, E& value)
{
    const auto it = import.find(key);
    if (it == import.end()) {
        return;
    }
    const auto found = it->is_string() ? enumFromName<E>(it->get<std::string>()) : std::nullopt;
    if (!found) {
        log::warn("Texture import setting '{}' has an unknown value {}, using the default", key, it->dump());

        return;
    }
    value = *found;
}

SliceBorders sliceFromJson(const nlohmann::json& import)
{
    const auto it = import.find(kSliceKey);
    if (it == import.end()) {
        return {};
    }
    if (!it->is_array() || it->size() != kSliceSides || !std::ranges::all_of(*it, [](const nlohmann::json& side) {
            return side.is_number_integer();
        })) {
        log::warn("Texture import setting '{}' is not four whole numbers: {}, using none", kSliceKey, it->dump());

        return {};
    }
    const auto side = [&](std::size_t index) {
        return std::max((*it)[index].get<int>(), 0);
    };

    return {.left = side(0), .top = side(1), .right = side(2), .bottom = side(3)};
}

} // namespace

TextureImport textureImportFromJson(const nlohmann::json& import)
{
    TextureImport result;
    if (!import.is_object()) {
        return result;
    }
    TextureSampling& sampling = result.sampling;
    readEnum(import, kColorSpaceKey, sampling.colorSpace);
    readEnum(import, kFilterKey, sampling.filter);
    readEnum(import, kWrapKey, sampling.wrap);
    if (const auto mipmaps = import.find(kMipmapsKey); mipmaps != import.end() && mipmaps->is_boolean()) {
        sampling.mipmaps = mipmaps->get<bool>();
    }
    readEnum(import, kUsageKey, result.usage);
    if (const auto compress = import.find(kCompressKey); compress != import.end() && compress->is_boolean()) {
        result.compress = compress->get<bool>();
    }
    result.slice = sliceFromJson(import);

    return result;
}

nlohmann::json toJson(const TextureImport& import)
{
    const TextureSampling defaults;
    const TextureSampling& sampling = import.sampling;
    nlohmann::json json = nlohmann::json::object();
    if (sampling.colorSpace != defaults.colorSpace) {
        json[kColorSpaceKey] = enumName(sampling.colorSpace);
    }
    if (sampling.filter != defaults.filter) {
        json[kFilterKey] = enumName(sampling.filter);
    }
    if (sampling.wrap != defaults.wrap) {
        json[kWrapKey] = enumName(sampling.wrap);
    }
    if (sampling.mipmaps != defaults.mipmaps) {
        json[kMipmapsKey] = sampling.mipmaps;
    }
    const TextureImport defaultImport;
    if (import.usage != defaultImport.usage) {
        json[kUsageKey] = enumName(import.usage);
    }
    if (import.compress != defaultImport.compress) {
        json[kCompressKey] = import.compress;
    }
    if (!import.slice.empty()) {
        const SliceBorders& slice = import.slice;
        json[kSliceKey] = std::array{slice.left, slice.top, slice.right, slice.bottom};
    }

    return json;
}

} // namespace yqlora
