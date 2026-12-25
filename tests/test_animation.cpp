#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/animation/Animation.hpp>
#include <yqlora/animation/AnimationFile.hpp>
#include <yqlora/animation/AnimationPose.hpp>
#include <yqlora/animation/TrackSampler.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/math/Curve.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceDatabase.hpp>
#include <yqlora/resource/ResourceReferences.hpp>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

AnimationKey key(float time, PropertyValue value, CurveTangent tangent = CurveTangent::Auto)
{
    return {.time = time, .value = std::move(value), .tangent = tangent};
}

AnimationTrack track(PropertyType type, std::vector<AnimationKey> keys)
{
    return {.node = "Body", .component = "Thing", .property = "value", .type = type, .keys = std::move(keys)};
}

TrackSampler sampler(const AnimationTrack& animated, const Property& property, const NodePathResolver& resolve = {})
{
    std::string error;
    auto made = TrackSampler::make(animated, property, resolve, error);
    REQUIRE_MESSAGE(made, error);

    return *made;
}

Property enumProperty()
{
    Property property = Property::field("mode", PropertyType::Enum);
    property.setEnumNames({"Off", "Slow", "Fast"});

    return property;
}

} // namespace

TEST_CASE("Animation: a float track gives the values of the same Curve for every tangent")
{
    const Property property = Property::field("value", PropertyType::Float);
    for (const CurveTangent tangent : {CurveTangent::Auto, CurveTangent::Linear, CurveTangent::Constant}) {
        const AnimationTrack animated = track(
            PropertyType::Float,
            {key(0.0f, 1.0f, tangent), key(1.0f, 4.0f, tangent), key(3.0f, 2.0f, tangent)}
        );
        const Curve curve{
            .keys = {
                {.time = 0.0f, .value = 1.0f, .tangent = tangent},
                {.time = 1.0f, .value = 4.0f, .tangent = tangent},
                {.time = 3.0f, .value = 2.0f, .tangent = tangent}
            }
        };
        const TrackSampler made = sampler(animated, property);
        for (const float time : {-1.0f, 0.0f, 0.25f, 0.5f, 1.0f, 1.7f, 2.9f, 3.0f, 5.0f}) {
            CHECK(std::get<float>(made.sample(time)) == doctest::Approx(evaluate(curve, time)));
        }
    }

    AnimationKey free = key(0.0f, 0.0f, CurveTangent::Free);
    free.outSlope.x = 3.0f;
    AnimationKey end = key(1.0f, 1.0f, CurveTangent::Free);
    end.inSlope.x = -1.0f;
    const Curve curve{
        .keys = {
            {.time = 0.0f, .value = 0.0f, .tangent = CurveTangent::Free, .outSlope = 3.0f},
            {.time = 1.0f, .value = 1.0f, .tangent = CurveTangent::Free, .inSlope = -1.0f}
        }
    };
    const TrackSampler made = sampler(track(PropertyType::Float, {free, end}), property);
    CHECK(std::get<float>(made.sample(0.3f)) == doctest::Approx(evaluate(curve, 0.3f)));
}

TEST_CASE("Animation: each component of a vector goes on its own")
{
    const Property property = Property::field("position", PropertyType::Vector3);
    const AnimationTrack animated = track(
        PropertyType::Vector3,
        {key(0.0f, Vec3(0.0f, 10.0f, 5.0f), CurveTangent::Linear),
         key(2.0f, Vec3(4.0f, 10.0f, -5.0f), CurveTangent::Linear)}
    );
    const Vec3 half = std::get<Vec3>(sampler(animated, property).sample(1.0f));
    CHECK(half.x == doctest::Approx(2.0f));
    CHECK(half.y == doctest::Approx(10.0f));
    CHECK(half.z == doctest::Approx(0.0f));
}

TEST_CASE("Animation: angles go as numbers, so 0 to 720 degrees spins twice")
{
    const Property property = Property::field("rotation", PropertyType::Vector3, PropertyHint::Angle);
    const AnimationTrack animated = track(
        PropertyType::Vector3,
        {key(0.0f, Vec3(0.0f), CurveTangent::Linear), key(2.0f, Vec3(0.0f, 720.0f, 0.0f), CurveTangent::Linear)}
    );
    CHECK(std::get<Vec3>(sampler(animated, property).sample(1.0f)).y == doctest::Approx(360.0f));
}

TEST_CASE("Animation: colours mix in linear RGB, alpha as a number")
{
    const Property property = Property::field("color", PropertyType::Vector4, PropertyHint::Color);
    const AnimationTrack animated = track(
        PropertyType::Vector4,
        {key(0.0f, Vec4(1.0f, 0.0f, 0.0f, 0.0f), CurveTangent::Linear),
         key(1.0f, Vec4(0.0f, 1.0f, 0.0f, 1.0f), CurveTangent::Linear)}
    );
    const Vec4 half = std::get<Vec4>(sampler(animated, property).sample(0.5f));
    // Половина в линейном - около 0.735 в sRGB, а не 0.5: жёлтый, а не тёмный.
    CHECK(half.r == doctest::Approx(math::linearToSrgb(0.5f)));
    CHECK(half.g == doctest::Approx(math::linearToSrgb(0.5f)));
    CHECK(half.r > 0.7f);
    CHECK(half.a == doctest::Approx(0.5f));
}

TEST_CASE("Animation: bool, int, enum, resource and node values step")
{
    const AnimationTrack visible = track(PropertyType::Bool, {key(0.0f, true), key(1.0f, false)});
    const TrackSampler bools = sampler(visible, Property::field("visible", PropertyType::Bool));
    CHECK(std::get<bool>(bools.sample(-1.0f)) == true);
    CHECK(std::get<bool>(bools.sample(0.99f)) == true);
    CHECK(std::get<bool>(bools.sample(1.0f)) == false);

    const AnimationTrack count = track(PropertyType::Int, {key(0.0f, 1), key(1.0f, 5)});
    CHECK(std::get<int>(sampler(count, Property::field("count", PropertyType::Int)).sample(0.9f)) == 1);

    const AnimationTrack mode = track(
        PropertyType::Enum,
        {key(0.0f, std::string("Off")), key(1.0f, std::string("Fast"))}
    );
    const TrackSampler modes = sampler(mode, enumProperty());
    CHECK(std::get<EnumValue>(modes.sample(0.5f)).value == 0);
    CHECK(std::get<EnumValue>(modes.sample(1.5f)).value == 2);

    const AnimationTrack mesh = track(PropertyType::Resource, {key(0.0f, ResourceRef{11}), key(1.0f, ResourceRef{22})});
    CHECK(std::get<ResourceRef>(sampler(mesh, Property::field("mesh", PropertyType::Resource)).sample(1.0f)).id == 22);

    const AnimationTrack target = track(
        PropertyType::Node,
        {key(0.0f, std::string("Left")), key(1.0f, std::string("Right"))}
    );
    const auto resolve = [](std::string_view path) {
        return NodeRef{path == "Right" ? NodeId{2} : NodeId{1}};
    };
    const TrackSampler targets = sampler(target, Property::field("target", PropertyType::Node), resolve);
    CHECK(std::get<NodeRef>(targets.sample(0.5f)).id == 1);
    CHECK(std::get<NodeRef>(targets.sample(1.0f)).id == 2);
}

TEST_CASE("Animation: a track of another type or with a wrong key is not bound")
{
    std::string error;
    const AnimationTrack floats = track(PropertyType::Float, {key(0.0f, 1.0f)});
    CHECK_FALSE(TrackSampler::make(floats, Property::field("position", PropertyType::Vector3), {}, error));
    CHECK(error.find("Vector3") != std::string::npos);

    const AnimationTrack wrongKey = track(PropertyType::Float, {key(0.0f, 1.0f), key(1.0f, true)});
    CHECK_FALSE(TrackSampler::make(wrongKey, Property::field("value", PropertyType::Float), {}, error));

    const AnimationTrack unknownName = track(PropertyType::Enum, {key(0.0f, std::string("Medium"))});
    CHECK_FALSE(TrackSampler::make(unknownName, enumProperty(), {}, error));
    CHECK(error.find("Medium") != std::string::npos);

    Property list = Property::field("items", PropertyType::List);
    CHECK_FALSE(TrackSampler::make(track(PropertyType::List, {}), list, {}, error));
}

TEST_CASE("Animation: the file goes through JSON and back, a broken track is kept as it was")
{
    AnimationData animation;
    animation.length = 2.0f;
    animation.loop = AnimationLoop::PingPong;
    AnimationKey free = key(1.0f, Vec3(0.0f, 90.0f, 0.0f), CurveTangent::Free);
    free.outSlope = Vec4(0.0f, 45.0f, 0.0f, 0.0f);
    animation.tracks.push_back(
        {.node = "Body/Arm",
         .component = "Transform3D",
         .property = "rotation",
         .type = PropertyType::Vector3,
         .keys = {key(0.0f, Vec3(0.0f), CurveTangent::Linear), free, key(2.0f, Vec3(0.0f))}}
    );
    animation.tracks.push_back(
        {.node = "Body",
         .component = "MeshRenderer",
         .property = "visible",
         .type = PropertyType::Bool,
         .keys = {key(1.5f, false)}}
    );
    animation.tracks.push_back(
        {.node = "",
         .component = "",
         .property = "mode",
         .type = PropertyType::Enum,
         .keys = {key(0.0f, std::string("Fast"))}}
    );
    animation.events.push_back({.time = 1.0f, .node = "", .component = "Footsteps", .method = "step"});

    nlohmann::json document = animationToJson(animation);
    CHECK(document["loop"] == "PingPong");
    CHECK(document["tracks"][0]["type"] == "Vector3");
    CHECK(document["tracks"][2]["keys"][0]["value"] == "Fast");

    // Ключ не того типа и тип, который не анимируется: дорожки не играют, но остаются в файле.
    const nlohmann::json broken = {
        {"node", "A"},
        {"component", ""},
        {"property", "value"},
        {"type", "Float"},
        {"keys", {{{"time", 0.0}, {"value", "text"}}}},
    };
    const nlohmann::json list =
        {{"node", ""}, {"property", "items"}, {"type", "List"}, {"keys", nlohmann::json::array()}};
    document["tracks"].push_back(broken);
    document["tracks"].push_back(list);

    std::string error;
    const auto loaded = animationFromJson(document, error);
    REQUIRE_MESSAGE(loaded, error);
    CHECK(loaded->length == 2.0f);
    CHECK(loaded->loop == AnimationLoop::PingPong);
    REQUIRE(loaded->tracks.size() == 5);
    CHECK(loaded->tracks[0] == animation.tracks[0]);
    CHECK(loaded->tracks[1] == animation.tracks[1]);
    CHECK(loaded->tracks[2] == animation.tracks[2]);
    CHECK_FALSE(loaded->tracks[3].unknownSource.empty());
    CHECK(loaded->tracks[3].keys.empty());
    CHECK_FALSE(loaded->tracks[4].unknownSource.empty());
    CHECK(loaded->events == animation.events);

    const nlohmann::json again = animationToJson(*loaded);
    CHECK(again["tracks"][3] == broken);
    CHECK(again["tracks"][4] == list);
}

TEST_CASE("Animation: keys and events are sorted on load, a document of another kind is an error")
{
    const nlohmann::json document = {
        {"length", 0.0},
        {"tracks",
         {{{"node", ""},
           {"property", "value"},
           {"type", "Float"},
           {"keys", {{{"time", 1.0}, {"value", 2.0}}, {{"time", 0.0}, {"value", 1.0}}}}}}},
        {"events", {{{"time", 0.5}, {"method", "b"}}, {{"time", 0.1}, {"method", "a"}}}},
        {"version", 1},
    };
    std::string error;
    const auto loaded = animationFromJson(document, error);
    REQUIRE_MESSAGE(loaded, error);
    CHECK(loaded->length == kMinAnimationLength);
    CHECK(loaded->tracks[0].keys[0].time == 0.0f);
    CHECK(loaded->events[0].method == "a");

    CHECK_FALSE(animationFromJson(nlohmann::json::array(), error));
    CHECK_FALSE(animationFromJson({{"loop", "Sometimes"}, {"version", 1}}, error));
    CHECK_FALSE(animationFromJson({{"version", 99}}, error));
}

TEST_CASE("Animation: a .yanim file loads through the cache, its switched resources are references")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    const std::filesystem::path directory = test::freshDirectory("animation");
    REQUIRE(Project::create(directory, "Game", registry));
    std::optional<Project> project(*Project::open(directory, registry));
    services.setProject(&*project);

    AnimationData animation;
    animation.length = 3.0f;
    animation.tracks.push_back(track(PropertyType::Resource, {key(0.0f, ResourceRef{7}), key(1.0f, ResourceRef{9})}));
    animation.tracks.push_back(track(PropertyType::Float, {key(0.0f, 1.0f)}));
    const std::filesystem::path file = directory / ("door" + std::string(kAnimationFileExtension));
    REQUIRE(writeAnimationFile(file, animation));
    const ResourceId id = project->resources().add(file);
    REQUIRE(id != 0);

    const AnimationData* loaded = services.resources().find<AnimationData>(id);
    REQUIRE(loaded);
    CHECK(*loaded == animation);

    ResourceReferences references;
    addEngineResourceReferences(references);
    const ReferenceFinder finder = references.find(AnimationData::kResourceKind);
    REQUIRE(finder);
    std::vector<ResourceId> found;
    const ReferenceContext context{services.resources(), project->resources(), registry};
    finder(loaded, context, found);
    CHECK(found == std::vector<ResourceId>{7, 9});
    services.setProject(nullptr);
}

TEST_CASE("Animation: a quaternion track turns the short way and stays a unit rotation")
{
    Property property = Property::field("quaternion", PropertyType::Vector4, PropertyHint::Quaternion);
    // 0 и 20 градусов вокруг Y, второй записан со знаком минус: тот же поворот.
    const Quat to = glm::angleAxis(glm::radians(20.0f), Vec3(0.0f, 1.0f, 0.0f));
    const AnimationTrack animated = track(
        PropertyType::Vector4,
        {key(0.0f, Vec4(0.0f, 0.0f, 0.0f, 1.0f), CurveTangent::Linear),
         key(1.0f, -Vec4(to.x, to.y, to.z, to.w), CurveTangent::Linear)}
    );
    const Vec4 half = std::get<Vec4>(sampler(animated, property).sample(0.5f));
    CHECK(glm::length(half) == doctest::Approx(1.0f));
    const Quat result(half.w, half.x, half.y, half.z);
    CHECK(glm::degrees(glm::angle(result)) == doctest::Approx(10.0f).epsilon(0.02));
}

TEST_CASE("Animation pose: rotations blend and add by the arc, steps switch at half way")
{
    const Property quaternion = Property::field("quaternion", PropertyType::Vector4, PropertyHint::Quaternion);
    const auto rotation = [](float degrees) {
        const Quat q = glm::angleAxis(glm::radians(degrees), Vec3(0.0f, 0.0f, 1.0f));

        return PropertyValue(Vec4(q.x, q.y, q.z, q.w));
    };
    const auto angle = [](const PropertyValue& value) {
        const Vec4 v = std::get<Vec4>(value);

        return glm::degrees(glm::angle(Quat(v.w, v.x, v.y, v.z)));
    };
    CHECK(angle(blendValue(rotation(0.0f), rotation(90.0f), 0.5f, quaternion)) == doctest::Approx(45.0f).epsilon(0.01));
    // К 30 прибавить половину поворота от 10 к 50 - это 50.
    CHECK(
        angle(addValue(rotation(30.0f), rotation(50.0f), rotation(10.0f), 0.5f, quaternion))
        == doctest::Approx(50.0f).epsilon(0.01)
    );

    const Property flag = Property::field("visible", PropertyType::Bool);
    CHECK(std::get<bool>(blendValue(true, false, 0.4f, flag)) == true);
    CHECK(std::get<bool>(blendValue(true, false, 0.6f, flag)) == false);
    CHECK(std::get<bool>(addValue(true, false, true, 1.0f, flag)) == true);

    const Property position = Property::field("position", PropertyType::Vector3);
    CHECK(std::get<Vec3>(blendValue(Vec3(0.0f), Vec3(4.0f), 0.25f, position)) == Vec3(1.0f));
    CHECK(std::get<Vec3>(addValue(Vec3(1.0f), Vec3(5.0f), Vec3(3.0f), 0.5f, position)) == Vec3(2.0f));
}
