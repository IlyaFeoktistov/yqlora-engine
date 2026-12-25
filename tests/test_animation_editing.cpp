#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/animation/AnimationFile.hpp>
#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/editor/AnimationEditing.hpp>
#include <yqlora/editor/AnimationTimeline.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/SphereCollider.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/reflection/TypeRegistry.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

const TrackAddress kPosition{.node = "Box", .component = "Transform3D", .property = "position"};
const TrackAddress kRotation{.node = "Box", .component = "Transform3D", .property = "rotation"};

float keyTime(const AnimationData& animation, std::size_t track, std::size_t key)
{
    return animation.tracks[track].keys[key].time;
}

// Проект с анимацией door.yanim (Box едет по x от 0 до 4 за 2 секунды) и
// сценой: корень с проигрывателем этой анимации и ребёнок Box.
struct Fixture {
    Fixture()
    {
        std::string error;
        const auto created = createProject(test::freshDirectory("animation_editing"), "Game", serializer, error);
        REQUIRE_MESSAGE(created, error);
        directory = created->directory();
        AnimationData door;
        door.length = 2.0f;
        setKey(door, kPosition, PropertyType::Vector3, 0.0f, Vec3(0.0f), false);
        setKey(door, kPosition, PropertyType::Vector3, 2.0f, Vec3(4.0f, 0.0f, 0.0f), false);
        for (AnimationKey& key : door.tracks[0].keys) {
            key.tangent = CurveTangent::Linear;
        }
        REQUIRE(writeAnimationFile(directory / "door.yanim", door));
        REQUIRE(session.open(*Project::open(directory, registry)));
        animation = session.project()->resources().id("door.yanim");
        REQUIRE(animation != 0);

        Node* root = session.scene().root();
        REQUIRE(root);
        box = &root->addChild<Node3D>("Box");
        auto& player = root->addComponent<AnimationPlayer>();
        player.animations.push_back({animation});
        REQUIRE(session.save());
        editing().choosePlayer(box);
        REQUIRE(editing().player() == &player);
        REQUIRE(editing().animation() == animation);
    }

    AnimationEditing& editing()
    {
        return session.animationEditing();
    }

    const Property& transformProperty(const char* name)
    {
        const TypeInfo* type = registry.find("Transform3D");
        for (const Property* property : registry.properties(*type)) {
            if (property->name() == name) {
                return *property;
            }
        }
        FAIL("no property");

        return *registry.properties(*type).front();
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    std::filesystem::path directory;
    ResourceId animation = 0;
    Node3D* box = nullptr;
};

} // namespace

TEST_CASE("Animation editing: snapping, a key at the same time is replaced, keys stay sorted")
{
    CHECK(snapTime(0.26f, 0.1f) == doctest::Approx(0.3f));
    CHECK(snapTime(0.26f, 0.0f) == 0.26f);

    AnimationData animation;
    setKey(animation, kPosition, PropertyType::Vector3, 1.0f, Vec3(1.0f), false);
    setKey(animation, kPosition, PropertyType::Vector3, 0.5f, Vec3(2.0f), false);
    const KeyRef replaced = setKey(animation, kPosition, PropertyType::Vector3, 1.0f, Vec3(3.0f), false);
    REQUIRE(animation.tracks.size() == 1);
    REQUIRE(animation.tracks[0].keys.size() == 2);
    CHECK(keyTime(animation, 0, 0) == 0.5f);
    CHECK(replaced == KeyRef{0, 1});
    CHECK(std::get<Vec3>(animation.tracks[0].keys[1].value) == Vec3(3.0f));
}

TEST_CASE("Animation editing: a rotation key of 10 degrees after one of 350 is stored as 370")
{
    AnimationData animation;
    setKey(animation, kRotation, PropertyType::Vector3, 0.0f, Vec3(0.0f, 350.0f, 0.0f), true);
    setKey(animation, kRotation, PropertyType::Vector3, 1.0f, Vec3(0.0f, 10.0f, 0.0f), true);
    CHECK(std::get<Vec3>(animation.tracks[0].keys[1].value).y == doctest::Approx(370.0f));
    // Первый ключ равняется на следующий.
    setKey(animation, kRotation, PropertyType::Vector3, 0.0f, Vec3(0.0f, -20.0f, 0.0f), true);
    CHECK(std::get<Vec3>(animation.tracks[0].keys[0].value).y == doctest::Approx(340.0f));
}

TEST_CASE("Animation editing: moving keys snaps them and replaces a key in the way, delete, copy and paste")
{
    AnimationData animation;
    for (const float time : {0.0f, 0.5f, 1.0f}) {
        setKey(animation, kPosition, PropertyType::Vector3, time, Vec3(time), false);
    }
    const std::vector<KeyRef> moved = moveKeys(animation, std::vector<KeyRef>{{0, 0}}, 0.47f, 0.1f);
    REQUIRE(animation.tracks[0].keys.size() == 2);
    REQUIRE(moved.size() == 1);
    CHECK(keyTime(animation, 0, moved[0].key) == doctest::Approx(0.5f));
    CHECK(std::get<Vec3>(animation.tracks[0].keys[moved[0].key].value) == Vec3(0.0f));
    CHECK(moveKeys(animation, std::vector<KeyRef>{{0, 0}}, -5.0f, 0.1f).front().key == 0);
    CHECK(keyTime(animation, 0, 0) == 0.0f);

    const CopiedKeys copied = copyKeys(animation, std::vector<KeyRef>{{0, 0}, {0, 1}});
    const std::vector<KeyRef> pasted = pasteKeys(animation, copied, 2.0f);
    CHECK(pasted.size() == 2);
    REQUIRE(animation.tracks[0].keys.size() == 4);
    CHECK(keyTime(animation, 0, 3) == doctest::Approx(3.0f));

    deleteKeys(animation, std::vector<KeyRef>{{0, 0}, {0, 3}});
    REQUIRE(animation.tracks[0].keys.size() == 2);
    CHECK(keyTime(animation, 0, 0) == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "Animation editing: paths and component addresses of tracks")
{
    Node& arm = box->addChild<Node3D>("Arm");
    CHECK(nodePath(*session.scene().root(), arm) == "Box/Arm");
    CHECK(nodePath(*session.scene().root(), *session.scene().root()) == "");
    CHECK_FALSE(nodePath(*box, *session.scene().root()));
    auto& first = box->addComponent<SphereCollider>();
    auto& second = box->addComponent<SphereCollider>();
    CHECK(componentAddress(*box, first, registry) == "SphereCollider");
    CHECK(componentAddress(*box, second, registry) == "SphereCollider#1");
}

TEST_CASE_FIXTURE(Fixture, "Animation editing: adding a key is undone and redone, saved with Ctrl+S")
{
    const Property& position = transformProperty("position");
    editing().setTime(1.0f);
    // Ключ берёт то, что сейчас на сцене, и во время предпросмотра.
    box->transform().setPosition(Vec3(1.0f, 2.0f, 3.0f));
    CHECK(editing().keyState(*box, &box->transform(), position) == KeyState::Track);
    REQUIRE(editing().addKey(*box, &box->transform(), position));
    CHECK(editing().keyState(*box, &box->transform(), position) == KeyState::Key);
    CHECK(editing().data()->tracks[0].keys.size() == 3);
    CHECK(session.modified());

    REQUIRE(session.undo());
    CHECK(editing().data()->tracks[0].keys.size() == 2);
    CHECK_FALSE(editing().modified());
    REQUIRE(session.redo());
    CHECK(editing().modified());

    REQUIRE(session.save());
    CHECK_FALSE(editing().modified());
    std::string error;
    const auto json = readJsonFile(directory / "door.yanim");
    REQUIRE(json);
    const auto written = animationFromJson(*json, error);
    REQUIRE(written);
    REQUIRE(written->tracks[0].keys.size() == 3);
    CHECK(std::get<Vec3>(written->tracks[0].keys[1].value) == Vec3(1.0f, 2.0f, 3.0f));
}

TEST_CASE_FIXTURE(Fixture, "Animation editing: Rec turns a change of a property into a key, one undo takes both back")
{
    editing().setTime(0.5f);
    editing().stopPreview();
    editing().setRecording(true);
    REQUIRE(editing().recording());
    TransformValues values = box->transform().values();
    values.position = Vec3(9.0f, 0.0f, 0.0f);
    REQUIRE(session.editing().setTransform(*box, values));
    REQUIRE(editing().data()->tracks.size() == 1);
    const auto& keys = editing().data()->tracks[0].keys;
    REQUIRE(keys.size() == 3);
    CHECK(keys[1].time == doctest::Approx(0.5f));
    CHECK(std::get<Vec3>(keys[1].value) == Vec3(9.0f, 0.0f, 0.0f));

    REQUIRE(session.undo());
    CHECK(editing().data()->tracks[0].keys.size() == 2);
    CHECK(box->transform().position() == Vec3(0.0f));

    // Без записи правка - только правка.
    editing().setRecording(false);
    REQUIRE(session.editing().setTransform(*box, values));
    CHECK(editing().data()->tracks[0].keys.size() == 2);
}

TEST_CASE_FIXTURE(Fixture, "Animation editing: the preview shows the animation and never makes the scene changed")
{
    box->transform().setPosition(Vec3(0.0f, 5.0f, 0.0f));
    REQUIRE(session.save());
    editing().setTime(1.0f);
    CHECK(box->transform().position().x == doctest::Approx(2.0f));
    session.refreshModified();
    CHECK_FALSE(session.sceneModified());
    // Сохранение во время предпросмотра пишет значения до него.
    REQUIRE(session.save());
    CHECK(box->transform().position().x == doctest::Approx(2.0f));

    editing().playPreview();
    session.update(0.5f, input);
    CHECK(editing().time() == doctest::Approx(1.5f));
    CHECK(box->transform().position().x == doctest::Approx(3.0f));

    editing().stopPreview();
    CHECK(box->transform().position() == Vec3(0.0f, 5.0f, 0.0f));
    // Файл сцены - со значениями до предпросмотра: без него сцена с ним совпадает.
    session.refreshModified();
    CHECK_FALSE(session.sceneModified());
}

TEST_CASE_FIXTURE(Fixture, "Animation editing: any node is animated with one command, its keys are saved with Ctrl+S")
{
    Node3D& lamp = session.scene().root()->addChild<Node3D>("Lamp");
    editing().choosePlayer(&lamp);
    REQUIRE(editing().player());
    // Лампа под корнем с проигрывателем: её можно анимировать и им, а свой
    // проигрыватель - для лампы, которая живёт сама по себе.
    REQUIRE(editing().animate(lamp, "", "Blink"));
    auto* player = lamp.getComponent<AnimationPlayer>();
    REQUIRE(player);
    REQUIRE(player->animations.size() == 1);
    const ResourceId blink = session.project()->resources().id("Blink.yanim");
    CHECK(player->animations.front().id == blink);
    CHECK(editing().player() == player);
    CHECK(editing().animation() == blink);
    CHECK_FALSE(editing().animate(lamp, "", "Blink"));

    editing().setTime(0.5f);
    editing().setRecording(true);
    TransformValues values = lamp.transform().values();
    values.position = Vec3(0.0f, 3.0f, 0.0f);
    REQUIRE(session.editing().setTransform(lamp, values));
    REQUIRE(editing().data()->tracks.size() == 1);
    CHECK(editing().data()->tracks[0].node.empty());
    REQUIRE(session.save());

    std::string error;
    const auto json = readJsonFile(directory / "Blink.yanim");
    REQUIRE(json);
    const auto written = animationFromJson(*json, error);
    REQUIRE(written);
    REQUIRE(written->tracks.size() == 1);
    CHECK(std::get<Vec3>(written->tracks[0].keys[0].value) == Vec3(0.0f, 3.0f, 0.0f));
}

TEST_CASE("Animation timeline: ticks by 1, 2 and 5, zoom keeps the time under the cursor, box selection")
{
    TimelineView view;
    view.pixelsPerSecond = 200.0f;
    CHECK(view.tickStep(60.0f) == doctest::Approx(0.5f));
    view.pixelsPerSecond = 20.0f;
    CHECK(view.tickStep(60.0f) == doctest::Approx(5.0f));

    view.pixelsPerSecond = 100.0f;
    view.scroll = 1.0f;
    const float before = view.xToTime(250.0f);
    view.zoomAt(250.0f, 2.0f);
    CHECK(view.pixelsPerSecond == doctest::Approx(200.0f));
    CHECK(view.xToTime(250.0f) == doctest::Approx(before));
    view.scrollBy(-100000.0f);
    CHECK(view.scroll == 0.0f);

    AnimationData animation;
    for (const float time : {0.0f, 1.0f, 2.0f}) {
        setKey(animation, kPosition, PropertyType::Vector3, time, Vec3(time), false);
        setKey(animation, kRotation, PropertyType::Vector3, time, Vec3(time), false);
    }
    const std::vector<std::size_t> rows{0, 1};
    CHECK(keysInBox(animation, rows, 1, 0, 2.5f, 0.5f) == std::vector<KeyRef>{{0, 1}, {0, 2}, {1, 1}, {1, 2}});
    CHECK(keysInBox(animation, rows, 1, 1, 0.0f, 0.0f) == std::vector<KeyRef>{{1, 0}});
}

TEST_CASE("Animation curves: a component curve, a key moved on one curve moves on all, a new key keeps the others")
{
    AnimationData animation;
    setKey(animation, kPosition, PropertyType::Vector3, 0.0f, Vec3(0.0f, 10.0f, 0.0f), false);
    setKey(animation, kPosition, PropertyType::Vector3, 2.0f, Vec3(4.0f, 10.0f, -2.0f), false);
    AnimationTrack& track = animation.tracks[0];
    for (AnimationKey& key : track.keys) {
        key.tangent = CurveTangent::Linear;
    }
    const Curve x = componentCurve(track, 0);
    REQUIRE(x.keys.size() == 2);
    CHECK(x.keys[1].value == 4.0f);
    CHECK(componentCurve(track, 1).keys[0].value == 10.0f);

    // Ключ взяли за y и сдвинули позже второго: он уходит в конец целиком.
    const std::size_t moved = moveTrackKey(track, 0, 1, 3.0f, 20.0f);
    CHECK(moved == 1);
    CHECK(track.keys[1].time == 3.0f);
    CHECK(std::get<Vec3>(track.keys[1].value) == Vec3(0.0f, 20.0f, 0.0f));
    CHECK(track.keys[0].time == 2.0f);

    // Новый ключ на x в 2.5: y и z - те, что кривые дают там.
    const std::size_t added = addTrackKey(track, 0, 2.5f, 7.0f);
    const Vec3 value = std::get<Vec3>(track.keys[added].value);
    CHECK(value.x == 7.0f);
    CHECK(value.y == doctest::Approx(15.0f));
    CHECK(value.z == doctest::Approx(-1.0f));

    // Free берёт наклоны, что были, и форма не прыгает.
    const float before = evaluate(componentCurve(track, 2), 2.25f);
    setTrackKeyTangent(track, added, CurveTangent::Free);
    CHECK(track.keys[added].tangent == CurveTangent::Free);
    CHECK(evaluate(componentCurve(track, 2), 2.25f) == doctest::Approx(before));

    const CurveView view = fitTrackView(track, 0.0f, 3.0f);
    CHECK(view.timeMax == 3.0f);
    CHECK(view.valueMax >= 20.0f);
    CHECK(view.valueMin <= -2.0f);
}
