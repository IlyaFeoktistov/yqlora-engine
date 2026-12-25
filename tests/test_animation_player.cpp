#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/LogSubscription.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <mutex>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

// Кадр короче предела GameTime (kDefaultMaxFrame), чтобы время не обрезалось.
constexpr float kFrame = 0.05f;
// Кадр, который перескакивает события: тоже не длиннее предела.
constexpr float kLongFrame = 0.1f;

// Цель событий анимации: считает звонки.
struct Bell final : Component {
    YQLORA_TYPE(Bell, Component)

    void ring()
    {
        ++rung;
    }

    int rung = 0;
};

// Запускает анимацию в первом onUpdate и запоминает, что видит в onLateUpdate.
struct Watcher final : Component {
    YQLORA_TYPE(Watcher, Component)

    void onUpdate(float /*deltaSeconds*/) override
    {
        if (!started) {
            owner()->getComponent<AnimationPlayer>()->play(animation);
            started = true;
        }
    }

    void onLateUpdate(float /*deltaSeconds*/) override
    {
        seen.push_back(box->transform().position().x);
    }

    Ref<AnimationData> animation;
    Node3D* box = nullptr;
    bool started = false;
    std::vector<float> seen;
};

AnimationKey key(float time, PropertyValue value)
{
    return {.time = time, .value = std::move(value), .tangent = CurveTangent::Linear};
}

// Box едет по x от 0 до 4 за length секунд.
AnimationData slide(float length = 2.0f, AnimationLoop loop = AnimationLoop::None, float to = 4.0f)
{
    AnimationData animation;
    animation.length = length;
    animation.loop = loop;
    animation.tracks.push_back(
        {.node = "Box",
         .component = "Transform3D",
         .property = "position",
         .type = PropertyType::Vector3,
         .keys = {key(0.0f, Vec3(0.0f)), key(length, Vec3(to, 0.0f, 0.0f))}}
    );

    return animation;
}

// Сообщения лога, пока жива запись.
struct LogRecord {
    LogRecord()
        : subscription(log::subscribe([this](log::Level /*level*/, std::string_view message) {
            const std::scoped_lock lock(mutex);
            messages.emplace_back(message);
        }))
    {
    }

    int count(std::string_view part)
    {
        const std::scoped_lock lock(mutex);
        int result = 0;
        for (const std::string& message : messages) {
            result += message.find(part) != std::string::npos ? 1 : 0;
        }

        return result;
    }

    std::mutex mutex;
    std::vector<std::string> messages;
    log::Subscription subscription;
};

struct Fixture {
    Fixture()
    {
        registry.registerComponent<Bell>().allowMultiple().method("ring", &Bell::ring);
        registry.registerComponent<Watcher>();
        scene.setPlaying(true);
        root = &scene.createRoot<Node3D>("Root");
        box = &root->addChild<Node3D>("Box");
        player = &root->addComponent<AnimationPlayer>();
    }

    void run(float seconds, float frame = kFrame)
    {
        const int frames = static_cast<int>(seconds / frame + 0.5f);
        for (int i = 0; i < frames; ++i) {
            scene.advance(frame);
        }
    }

    Ref<AnimationData> add(AnimationData animation)
    {
        return addRuntimeAnimation(services, std::move(animation));
    }

    float x() const
    {
        return box->transform().position().x;
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* root = nullptr;
    Node3D* box = nullptr;
    AnimationPlayer* player = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: after a frame the property has the value of the time")
{
    player->play(add(slide()));
    run(1.0f);
    CHECK(player->time() == doctest::Approx(1.0f));
    CHECK(x() == doctest::Approx(2.0f));
    CHECK(player->isPlaying());

    run(1.5f);
    CHECK(x() == doctest::Approx(4.0f));
    CHECK_FALSE(player->isPlaying());
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: a script that plays in onUpdate sees the values in onLateUpdate")
{
    auto& watcher = root->addComponent<Watcher>();
    watcher.animation = add(slide());
    watcher.box = box;
    run(kFrame * 2.0f);
    REQUIRE(watcher.seen.size() == 2);
    CHECK(watcher.seen[0] == doctest::Approx(4.0f * kFrame / 2.0f));
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: a track of a renamed node is skipped with one message")
{
    LogRecord record;
    box->setName("Crate");
    player->play(add(slide()));
    run(0.5f);
    CHECK(x() == 0.0f);
    CHECK(record.count("Box") == 1);
    CHECK(record.count("no such node") == 1);
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: an event is called once when a frame jumps over it, every pass of a loop")
{
    auto& bell = box->addComponent<Bell>();
    AnimationData animation = slide(1.0f);
    animation.events.push_back({.time = 0.55f, .node = "Box", .component = "Bell", .method = "ring"});
    player->play(add(animation));
    run(1.0f, kLongFrame);
    CHECK(bell.rung == 1);

    bell.rung = 0;
    animation.loop = AnimationLoop::Loop;
    player->play(add(animation));
    run(3.0f, kLongFrame);
    CHECK(bell.rung == 3);
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: events at the start and at the end of a one-shot are called once")
{
    auto& bell = box->addComponent<Bell>();
    AnimationData animation = slide(1.0f);
    animation.events.push_back({.time = 0.0f, .node = "Box", .component = "Bell", .method = "ring"});
    animation.events.push_back({.time = 1.0f, .node = "Box", .component = "Bell", .method = "ring"});
    player->play(add(animation));
    run(2.0f);
    CHECK(bell.rung == 2);
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: stop goes to the start and keeps the values")
{
    player->play(add(slide()));
    run(1.0f);
    player->stop();
    run(0.5f);
    CHECK(player->time() == 0.0f);
    CHECK_FALSE(player->isPlaying());
    CHECK(x() == doctest::Approx(2.0f));
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: a new revision of the animation keeps the time")
{
    const Ref<AnimationData> animation = add(slide());
    player->play(animation);
    run(1.0f);
    REQUIRE(updateRuntimeAnimation(services, animation, slide(2.0f, AnimationLoop::None, 8.0f)));
    run(kFrame);
    CHECK(player->time() == doctest::Approx(1.0f + kFrame));
    CHECK(x() == doctest::Approx(4.0f * (1.0f + kFrame)));
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: the end calls onFinished, negative speed plays from the end")
{
    int finished = 0;
    auto& listener = root->addComponent<Bell>();
    player->onFinished
        .connect(
            listener,
            [&] {
                ++finished;
            }
        )
        .release();
    player->speed = -2.0f;
    player->play(add(slide()));
    CHECK(player->time() == doctest::Approx(2.0f));
    run(0.5f);
    CHECK(x() == doctest::Approx(2.0f));
    run(1.0f);
    CHECK(x() == doctest::Approx(0.0f));
    CHECK(finished == 1);
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: Loop starts again, PingPong comes back")
{
    player->play(add(slide(1.0f, AnimationLoop::Loop)));
    run(1.5f);
    CHECK(player->time() == doctest::Approx(0.5f));
    CHECK(player->isPlaying());

    player->play(add(slide(1.0f, AnimationLoop::PingPong)));
    run(1.25f);
    CHECK(player->time() == doctest::Approx(0.75f));
    CHECK(x() == doctest::Approx(3.0f));
    run(1.0f);
    CHECK(player->time() == doctest::Approx(0.25f));
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: the time scale pauses it, unscaled plays on")
{
    player->play(add(slide()));
    scene.time().setScale(0.0f);
    run(0.5f);
    CHECK(x() == 0.0f);

    player->unscaled = true;
    run(0.5f);
    CHECK(x() == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: pause holds, seek writes the values on pause too")
{
    player->play(add(slide()));
    run(0.5f);
    player->pause();
    run(0.5f);
    CHECK(x() == doctest::Approx(1.0f));
    CHECK(player->isPaused());
    player->seek(1.5f);
    run(kFrame);
    CHECK(x() == doctest::Approx(3.0f));
    player->resume();
    run(0.5f);
    CHECK(x() == doctest::Approx(4.0f));
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: node properties, the second component of a type and a root node")
{
    auto& first = box->addComponent<Bell>();
    auto& second = box->addComponent<Bell>();
    AnimationData animation;
    animation.length = 1.0f;
    animation.tracks.push_back(
        {.node = "Box", .component = "", .property = "active", .type = PropertyType::Bool, .keys = {key(0.5f, false)}}
    );
    animation.tracks.push_back(
        {.node = "Box",
         .component = "Bell#1",
         .property = "enabled",
         .type = PropertyType::Bool,
         .keys = {key(0.0f, false)}}
    );
    auto& other = root->addChild<Node3D>("Other");
    auto& otherPlayer = other.addComponent<AnimationPlayer>();
    otherPlayer.root = NodeRef{root->id()};
    otherPlayer.play(add(animation));
    run(1.0f);
    CHECK_FALSE(box->active());
    CHECK(first.enabled());
    CHECK_FALSE(second.enabled());
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: autoplay starts with the game, nothing is written while nothing plays")
{
    box->transform().setPosition(Vec3(7.0f, 0.0f, 0.0f));
    run(0.5f);
    CHECK(x() == 7.0f);

    auto& other = root->addChild<Node3D>("Other");
    auto& autoplayer = other.addComponent<AnimationPlayer>();
    autoplayer.root = NodeRef{root->id()};
    autoplayer.autoplay = add(slide());
    run(1.0f);
    CHECK(autoplayer.isPlaying());
    CHECK(x() > 0.0f);
    CHECK(x() < 4.0f);
}

namespace {

// Box стоит на x = value всё время.
AnimationData holdAt(float value, const char* node = "Box")
{
    AnimationData animation;
    animation.length = 1.0f;
    animation.loop = AnimationLoop::Loop;
    animation.tracks.push_back(
        {.node = node,
         .component = "Transform3D",
         .property = "position",
         .type = PropertyType::Vector3,
         .keys = {key(0.0f, Vec3(value, 0.0f, 0.0f))}}
    );

    return animation;
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: halfway through a cross fade the value is halfway between the animations")
{
    player->play(add(holdAt(0.0f)));
    run(0.2f);
    player->crossFade(add(holdAt(10.0f)), 1.0f);
    run(0.5f);
    CHECK(x() == doctest::Approx(5.0f).epsilon(0.02));
    run(0.7f);
    CHECK(x() == doctest::Approx(10.0f));
}

TEST_CASE_FIXTURE(Fixture, "AnimationPlayer: a masked layer changes only its own branch, over the base")
{
    auto& arm = root->addChild<Node3D>("Arm");
    AnimationData base = holdAt(1.0f);
    base.tracks.push_back(holdAt(1.0f, "Arm").tracks.front());
    AnimationData wave = holdAt(5.0f);
    wave.tracks.push_back(holdAt(5.0f, "Arm").tracks.front());
    player->layers.push_back({.name = "Wave", .mask = {NodeRef{arm.id()}}});
    player->play(add(base));
    REQUIRE(player->playLayer("Wave", add(wave), 0.0f));
    CHECK_FALSE(player->playLayer("Nope", add(wave), 0.0f));
    run(0.2f);
    CHECK(x() == doctest::Approx(1.0f));
    CHECK(arm.transform().position().x == doctest::Approx(5.0f));

    // Половинный вес - половина пути от основы к слою.
    REQUIRE(player->setLayerWeight("Wave", 0.5f));
    run(kFrame);
    CHECK(arm.transform().position().x == doctest::Approx(3.0f));

    // Слой отпускает за секунду: к концу - снова основа.
    player->setLayerWeight("Wave", 1.0f);
    REQUIRE(player->stopLayer("Wave", 1.0f));
    run(1.2f);
    CHECK(arm.transform().position().x == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(
    Fixture,
    "AnimationPlayer: an additive layer adds its change from its first frame, nothing with weight 0"
)
{
    player->layers.push_back({.name = "Breathe", .weight = 0.0f, .blend = AnimationBlend::Additive});
    player->play(add(holdAt(3.0f)));
    // Прибавка: от 0 в первом кадре до 2 к концу.
    REQUIRE(player->playLayer("Breathe", add(slide(1.0f, AnimationLoop::Loop, 2.0f)), 0.0f));
    run(0.5f);
    CHECK(x() == doctest::Approx(3.0f));
    player->setLayerWeight("Breathe", 1.0f);
    run(kFrame);
    CHECK(x() == doctest::Approx(3.0f + 2.0f * (0.5f + kFrame)).epsilon(0.02));
}
