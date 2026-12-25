#include "yqlora/animation/AnimationFile.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/resource/ResourceReferences.hpp"

#include <array>
#include <format>
#include <utility>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstAnimationVersion = 1;
constexpr std::array<Migration, 0> kAnimationMigrations{};
constexpr FileFormat kAnimationFormat{"Animation", kFirstAnimationVersion, kAnimationMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kAnimationFileExtension};

constexpr const char* kLengthKey = "length";
constexpr const char* kLoopKey = "loop";
constexpr const char* kTracksKey = "tracks";
constexpr const char* kEventsKey = "events";
constexpr const char* kNodeKey = "node";
constexpr const char* kComponentKey = "component";
constexpr const char* kPropertyKey = "property";
constexpr const char* kTypeKey = "type";
constexpr const char* kKeysKey = "keys";
constexpr const char* kTimeKey = "time";
constexpr const char* kValueKey = "value";
constexpr const char* kTangentKey = "tangent";
constexpr const char* kInSlopeKey = "inSlope";
constexpr const char* kOutSlopeKey = "outSlope";
constexpr const char* kMethodKey = "method";

// Описание значения ключа: по нему значение читается и пишется тем же кодом,
// что свойства в файлах сцен.
Property keyProperty(PropertyType trackType)
{
    return Property::field(kValueKey, keyValueType(trackType));
}

// Строка поля key; пусто, если его нет. nullopt, если оно не строка.
std::optional<std::string> optionalString(const Json& object, const char* key)
{
    const auto found = object.find(key);
    if (found == object.end()) {
        return std::string();
    }
    if (!found->is_string()) {
        return std::nullopt;
    }

    return found->get<std::string>();
}

// Наклоны: число у float, массив чисел у векторов.
std::optional<Vec4> slopeFromJson(const Json& json, PropertyType type)
{
    switch (type) {
    case PropertyType::Float:
        if (json.is_number()) {
            return Vec4(json.get<float>(), 0.0f, 0.0f, 0.0f);
        }
        return std::nullopt;
    case PropertyType::Vector2: {
        const auto value = vectorFromJson<Vec2>(json);
        return value ? std::optional(Vec4(*value, 0.0f, 0.0f)) : std::nullopt;
    }
    case PropertyType::Vector3: {
        const auto value = vectorFromJson<Vec3>(json);
        return value ? std::optional(Vec4(*value, 0.0f)) : std::nullopt;
    }
    case PropertyType::Vector4: return vectorFromJson<Vec4>(json);
    default: return std::nullopt;
    }
}

Json slopeToJson(const Vec4& slope, PropertyType type)
{
    switch (type) {
    case PropertyType::Float: return slope.x;
    case PropertyType::Vector2: return vectorToJson(Vec2(slope));
    case PropertyType::Vector3: return vectorToJson(Vec3(slope));
    default: return vectorToJson(slope);
    }
}

std::optional<AnimationKey> keyFromJson(
    const Json& item,
    PropertyType type,
    const Property& valueProperty,
    std::string& error
)
{
    const auto time = item.is_object() ? item.find(kTimeKey) : item.end();
    if (!item.is_object() || time == item.end() || !time->is_number()) {
        error = "a key has no time";

        return std::nullopt;
    }
    AnimationKey key;
    key.time = time->get<float>();
    const auto value = item.find(kValueKey);
    auto parsed = value != item.end() ? valueFromJson(*value, valueProperty) : std::nullopt;
    if (!parsed) {
        error = std::format("the key at {} s is not {}", key.time, enumName(keyValueType(type)));

        return std::nullopt;
    }
    key.value = std::move(*parsed);
    if (const auto tangent = item.find(kTangentKey); tangent != item.end()) {
        const auto parsedTangent = tangent->is_string() ? enumFromName<CurveTangent>(tangent->get<std::string>())
                                                        : std::nullopt;
        if (!parsedTangent) {
            error = std::format("the key at {} s has a wrong tangent", key.time);

            return std::nullopt;
        }
        key.tangent = *parsedTangent;
    }
    if (key.tangent == CurveTangent::Free && isInterpolated(type)) {
        const auto in = item.find(kInSlopeKey);
        const auto out = item.find(kOutSlopeKey);
        const auto inSlope = in != item.end() ? slopeFromJson(*in, type) : std::nullopt;
        const auto outSlope = out != item.end() ? slopeFromJson(*out, type) : std::nullopt;
        if (!inSlope || !outSlope) {
            error = std::format("the key at {} s has wrong slopes", key.time);

            return std::nullopt;
        }
        key.inSlope = *inSlope;
        key.outSlope = *outSlope;
    }

    return key;
}

// Дорожка из элемента списка. Не читается - хранит себя как была в файле, с
// сообщением в лог: остальные дорожки играют.
AnimationTrack trackFromJson(const Json& item)
{
    AnimationTrack track;
    const auto keep = [&](const std::string& reason) {
        log::warn("An animation track is skipped and kept in the file: {}", reason);
        track.keys.clear();
        track.unknownSource = item.dump();

        return track;
    };
    if (!item.is_object()) {
        return keep("not an object");
    }
    const auto node = optionalString(item, kNodeKey);
    const auto component = optionalString(item, kComponentKey);
    const auto property = optionalString(item, kPropertyKey);
    if (!node || !component || !property || property->empty()) {
        return keep("no node, component or property");
    }
    track.node = *node;
    track.component = *component;
    track.property = *property;
    const auto type = item.find(kTypeKey);
    const auto parsedType = type != item.end() && type->is_string()
                                ? enumFromName<PropertyType>(type->get<std::string>())
                                : std::nullopt;
    if (!parsedType || !isAnimatable(*parsedType)) {
        return keep(std::format("'{}' has a type that is not animated", track.property));
    }
    track.type = *parsedType;
    const auto keys = item.find(kKeysKey);
    if (keys != item.end() && !keys->is_array()) {
        return keep(std::format("keys of '{}' are not a list", track.property));
    }
    if (keys != item.end()) {
        const Property valueProperty = keyProperty(track.type);
        for (const Json& keyItem : *keys) {
            std::string error;
            auto key = keyFromJson(keyItem, track.type, valueProperty, error);
            if (!key) {
                return keep(std::format("'{}': {}", track.property, error));
            }
            track.keys.push_back(std::move(*key));
        }
    }

    return track;
}

Json trackToJson(const AnimationTrack& track)
{
    if (!track.unknownSource.empty()) {
        Json source = Json::parse(track.unknownSource, nullptr, false);

        return source.is_discarded() ? Json::object() : source;
    }
    const Property valueProperty = keyProperty(track.type);
    Json keys = Json::array();
    for (const AnimationKey& key : track.keys) {
        Json item{{kTimeKey, key.time}, {kValueKey, valueToJson(valueProperty, key.value)}};
        if (isInterpolated(track.type)) {
            item[kTangentKey] = enumName(key.tangent);
            if (key.tangent == CurveTangent::Free) {
                item[kInSlopeKey] = slopeToJson(key.inSlope, track.type);
                item[kOutSlopeKey] = slopeToJson(key.outSlope, track.type);
            }
        }
        keys.push_back(std::move(item));
    }

    return Json{
        {kNodeKey, track.node},
        {kComponentKey, track.component},
        {kPropertyKey, track.property},
        {kTypeKey, enumName(track.type)},
        {kKeysKey, std::move(keys)},
    };
}

std::optional<AnimationEvent> eventFromJson(const Json& item)
{
    const auto time = item.is_object() ? item.find(kTimeKey) : item.end();
    if (!item.is_object() || time == item.end() || !time->is_number()) {
        return std::nullopt;
    }
    const auto node = optionalString(item, kNodeKey);
    const auto component = optionalString(item, kComponentKey);
    const auto method = optionalString(item, kMethodKey);
    if (!node || !component || !method || method->empty()) {
        return std::nullopt;
    }

    return AnimationEvent{.time = time->get<float>(), .node = *node, .component = *component, .method = *method};
}

Json eventToJson(const AnimationEvent& event)
{
    return Json{
        {kTimeKey, event.time},
        {kNodeKey, event.node},
        {kComponentKey, event.component},
        {kMethodKey, event.method},
    };
}

} // namespace

std::optional<AnimationData> animationFromJson(const Json& document, std::string& error)
{
    if (!document.is_object()) {
        error = "not a JSON object";

        return std::nullopt;
    }
    Json migrated = document;
    if (!kAnimationFormat.migrate(migrated)) {
        error = "the format version is not supported";

        return std::nullopt;
    }
    AnimationData animation;
    if (const auto length = migrated.find(kLengthKey); length != migrated.end()) {
        if (!length->is_number()) {
            error = "length is not a number";

            return std::nullopt;
        }
        animation.length = length->get<float>();
    }
    if (const auto loop = migrated.find(kLoopKey); loop != migrated.end()) {
        const auto parsed = loop->is_string() ? enumFromName<AnimationLoop>(loop->get<std::string>()) : std::nullopt;
        if (!parsed) {
            error = "loop is not None, Loop or PingPong";

            return std::nullopt;
        }
        animation.loop = *parsed;
    }
    if (const auto tracks = migrated.find(kTracksKey); tracks != migrated.end()) {
        if (!tracks->is_array()) {
            error = "tracks are not a list";

            return std::nullopt;
        }
        for (const Json& item : *tracks) {
            animation.tracks.push_back(trackFromJson(item));
        }
    }
    if (const auto events = migrated.find(kEventsKey); events != migrated.end()) {
        if (!events->is_array()) {
            error = "events are not a list";

            return std::nullopt;
        }
        for (const Json& item : *events) {
            auto event = eventFromJson(item);
            if (!event) {
                error = "an event has no time or method";

                return std::nullopt;
            }
            animation.events.push_back(std::move(*event));
        }
    }

    return sanitized(std::move(animation));
}

Json animationToJson(const AnimationData& animation)
{
    Json tracks = Json::array();
    for (const AnimationTrack& track : animation.tracks) {
        tracks.push_back(trackToJson(track));
    }
    Json events = Json::array();
    for (const AnimationEvent& event : animation.events) {
        events.push_back(eventToJson(event));
    }
    Json document{
        {kLengthKey, animation.length},
        {kLoopKey, enumName(animation.loop)},
        {kTracksKey, std::move(tracks)},
        {kEventsKey, std::move(events)},
    };
    kAnimationFormat.stamp(document);

    return document;
}

void animationReferences(const void* data, const ReferenceContext& /*context*/, std::vector<ResourceId>& out)
{
    for (const AnimationTrack& track : static_cast<const AnimationData*>(data)->tracks) {
        for (const AnimationKey& key : track.keys) {
            collectResourceIds(key.value, out);
        }
    }
}

bool writeAnimationFile(const std::filesystem::path& file, const AnimationData& animation)
{
    return writeJsonFile(file, animationToJson(animation));
}

std::span<const std::string_view> AnimationLoader::extensions() const
{
    return kExtensions;
}

std::string_view AnimationLoader::kind() const
{
    return AnimationData::kResourceKind;
}

LoadResult AnimationLoader::load(const LoadRequest& request) const
{
    const auto json = parseJson(request.bytes);
    if (!json) {
        return loadError("the file is not readable JSON");
    }
    std::string error;
    auto animation = animationFromJson(*json, error);
    if (!animation) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*animation)));

    return result;
}

} // namespace yqlora
