#include "AudioFixture.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioClip.hpp>
#include <yqlora/audio/AudioListener.hpp>
#include <yqlora/audio/AudioRuntime.hpp>
#include <yqlora/audio/AudioSettings.hpp>
#include <yqlora/audio/AudioSource.hpp>
#include <yqlora/audio/AudioSpatial.hpp>
#include <yqlora/audio/AudioVoice.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;

namespace {

// Тон для направления, Гц.
constexpr float kDirectionTone = 2000.0f;

} // namespace

TEST_CASE("Audio sources: rolloff, cone and doppler of the spatial mix")
{
    const auto gainAt = [](AudioRolloff rolloff, float distance) {
        SpatialSound sound;
        sound.rolloff = rolloff;

        return rolloffGain(sound, distance);
    };
    CHECK(gainAt(AudioRolloff::Inverse, 0.5f) == doctest::Approx(1.0f));
    CHECK(gainAt(AudioRolloff::Inverse, 4.0f) == doctest::Approx(0.25f));
    // Обратное за maxDistance не падает, ровное - ноль.
    CHECK(gainAt(AudioRolloff::Inverse, 100.0f) == doctest::Approx(0.02f));
    CHECK(gainAt(AudioRolloff::Linear, 25.5f) == doctest::Approx(0.5f));
    CHECK(gainAt(AudioRolloff::Linear, 60.0f) == doctest::Approx(0.0f));
    CHECK(gainAt(AudioRolloff::Exponential, 2.0f) < 0.5f);
    // Своя кривая: время - метры.
    SpatialSound custom;
    custom.rolloff = AudioRolloff::Custom;
    custom.rolloffCurve.keys = {
        {.time = 0.0f, .value = 1.0f, .tangent = CurveTangent::Linear},
        {.time = 10.0f, .value = 0.0f, .tangent = CurveTangent::Linear}
    };
    CHECK(rolloffGain(custom, 5.0f) == doctest::Approx(0.5f));
    CHECK(rolloffGain(custom, 20.0f) == doctest::Approx(0.0f));

    const AudioEar ear;
    // Громкоговоритель смотрит от слушателя: сзади слышно долю outer.
    SpatialSound cone;
    cone.coneInnerAngle = 60.0f;
    cone.coneOuterAngle = 120.0f;
    cone.coneOuterVolume = 0.25f;
    const AudioEmitter facingAway{.position = {0.0f, 0.0f, -1.0f}, .forward = {0.0f, 0.0f, -1.0f}};
    const AudioEmitter facingEar{.position = {0.0f, 0.0f, -1.0f}, .forward = {0.0f, 0.0f, 1.0f}};
    CHECK(spatialize(cone, facingAway, ear).gain == doctest::Approx(0.25f));
    CHECK(spatialize(cone, facingEar, ear).gain == doctest::Approx(1.0f));

    // Едет к слушателю - выше, от него - ниже; spatial 0 - без пространства.
    const SpatialSound plain;
    const AudioEmitter coming{.position = {0.0f, 0.0f, -10.0f}, .velocity = {0.0f, 0.0f, 30.0f}};
    const AudioEmitter going{.position = {0.0f, 0.0f, -10.0f}, .velocity = {0.0f, 0.0f, -30.0f}};
    CHECK(spatialize(plain, coming, ear).pitch > 1.05f);
    CHECK(spatialize(plain, going, ear).pitch < 0.95f);
    SpatialSound flat;
    flat.spatial = 0.0f;
    const SpatialMix none = spatialize(flat, coming, ear);
    CHECK(none.gain == 1.0f);
    CHECK(none.pan == 0.0f);
    CHECK(none.pitch == 1.0f);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio sources: a source to the right of the listener is louder in the right channel")
{
    // Тон, а не ровный звук: разницу между ушами HRTF даёт на средних и
    // высоких частотах.
    AudioSource& right = source("Right", {3.0f, 0.0f, 0.0f}, clip(1.0f, kDirectionTone));
    right.setLoop(true);
    right.play();
    const Loudness heard = run(0.2f);
    CHECK(heard.right > 0.0f);
    CHECK(heard.right > heard.left * 2.0f);

    // Слушатель развернулся: тот же источник слева.
    ear->transform().setRotationDegrees({0.0f, 180.0f, 0.0f});
    tick();
    const Loudness turned = run(0.2f);
    CHECK(turned.left > turned.right * 2.0f);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio sources: a listener hears from its hearFrom node and turns with its own")
{
    // Уши далеко за пределом слышимости, а слышат с головы в начале координат.
    ear->transform().setPosition({0.0f, 0.0f, 200.0f});
    auto& head = scene.root()->addChild<Node3D>("Head");
    ear->getComponent<AudioListener>()->hearFrom = NodeRef{head.id()};
    AudioSource& right = source("Right", {3.0f, 0.0f, 0.0f}, clip(1.0f, kDirectionTone));
    SpatialSound silentFar = right.spatialSound();
    silentFar.rolloff = AudioRolloff::Linear;
    right.setSpatialSound(silentFar);
    right.setLoop(true);
    right.play();
    const Loudness heard = run(0.2f);
    CHECK(scene.system<AudioWorld>()->listenerPosition() == Vec3(0.0f));
    CHECK(heard.right > heard.left * 2.0f);

    // Поворот - от узла ушей, а не от головы.
    ear->transform().setRotationDegrees({0.0f, 180.0f, 0.0f});
    tick();
    const Loudness turned = run(0.2f);
    CHECK(turned.left > turned.right * 2.0f);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio sources: past maxDistance a linear rolloff is silent, an inverse one is not")
{
    AudioSource& far = source("Far", {0.0f, 0.0f, -60.0f}, clip(1.0f));
    far.setLoop(true);
    SpatialSound spatial;
    spatial.rolloff = AudioRolloff::Linear;
    far.setSpatialSound(spatial);
    far.play();
    tick();
    CHECK(run(0.2f).total() < kSilence);

    spatial.rolloff = AudioRolloff::Inverse;
    far.setSpatialSound(spatial);
    tick();
    CHECK(run(0.2f).total() > kSilence);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio sources: pitch 2 halves the length")
{
    const auto lengthAt = [&](float pitch) {
        AudioSource& sound = source("Sound", Vec3(0.0f), clip(0.25f));
        SpatialSound flat;
        flat.spatial = 0.0f;
        sound.setSpatialSound(flat);
        sound.setPitch(pitch);
        sound.play();
        const std::size_t frames = run(0.5f).soundingFrames;
        scene.destroy(*sound.owner());
        tick();

        return static_cast<float>(frames);
    };
    const float normal = lengthAt(1.0f);
    const float fast = lengthAt(2.0f);
    CHECK(normal == doctest::Approx(0.25f * kAudioSampleRate).epsilon(0.02));
    CHECK(fast == doctest::Approx(normal / 2.0f).epsilon(0.03));
}

TEST_CASE_FIXTURE(
    AudioFixture,
    "Audio sources: over the limit the least important goes virtual and comes back at the right time"
)
{
    const Ref<AudioClipAsset> sound = clip(3.0f);
    std::vector<AudioSource*> loud;
    for (int i = 0; i < kDefaultMaxVoices; ++i) {
        AudioSource& each = source("Loud " + std::to_string(i), Vec3(0.0f), sound);
        each.play();
        loud.push_back(&each);
    }
    AudioSource& quiet = source("Quiet", Vec3(0.0f), sound);
    quiet.setPriority(0);
    quiet.play();
    tick();
    REQUIRE(quiet.voice());
    CHECK(quiet.voice()->isVirtual());
    CHECK_FALSE(loud.front()->voice()->isVirtual());
    // Виртуальный идёт по часам игры, молча.
    run(0.5f);
    CHECK(quiet.isPlaying());
    CHECK(quiet.time() == doctest::Approx(0.5f + kFrame).epsilon(0.05));

    loud.front()->stop();
    tick();
    CHECK_FALSE(quiet.voice()->isVirtual());
    CHECK(quiet.time() == doctest::Approx(0.5f + 2.0f * kFrame).epsilon(0.05));
}

TEST_CASE_FIXTURE(AudioFixture, "Audio sources: onFinished comes once, a loop never finishes, stop is not a finish")
{
    AudioSource& shot = source("Shot", Vec3(0.0f), clip(0.1f));
    int finished = 0;
    shot.onFinished
        .connect(
            shot,
            [&] {
                ++finished;
            }
        )
        .release();
    shot.play();
    run(0.5f);
    CHECK(finished == 1);
    CHECK_FALSE(shot.isPlaying());
    // Доигравший начинается снова и снова звучит.
    shot.play();
    CHECK(run(0.05f).total() > kSilence);
    run(0.3f);
    CHECK(finished == 2);

    shot.setLoop(true);
    shot.play();
    run(0.5f);
    CHECK(shot.isPlaying());
    shot.stop();
    run(0.1f);
    CHECK(finished == 2);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio sources: a paused game and a paused runtime hold the sound where it was")
{
    AudioSource& music = source("Music", Vec3(0.0f), clip(2.0f));
    music.play();
    run(0.25f);
    const float before = music.time();
    CHECK(before > 0.2f);

    scene.time().setScale(0.0f);
    tick();
    CHECK(run(0.25f).total() < kSilence);
    CHECK(music.time() == doctest::Approx(before).epsilon(0.05));
    scene.time().setScale(1.0f);
    CHECK(run(0.1f).total() > kSilence);

    services.audio().setPaused(true);
    const float paused = music.time();
    CHECK(run(0.25f).total() < kSilence);
    CHECK(music.time() == doctest::Approx(paused).epsilon(0.01));
    services.audio().setPaused(false);
    CHECK(run(0.1f).total() > kSilence);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio sources: one-shots play out and go, the edited scene stays silent")
{
    AudioWorld* world = scene.system<AudioWorld>();
    REQUIRE(world);
    CHECK(world->playOneShot(clip(0.1f), {0.0f, 0.0f, -2.0f}));
    CHECK(world->oneShotCount() == 1);
    CHECK(run(0.05f).total() > kSilence);
    run(0.3f);
    CHECK(world->oneShotCount() == 0);
    CHECK_FALSE(world->playOneShot(Ref<AudioClipAsset>{}, Vec3(0.0f)));

    Scene edited(services);
    edited.createRoot<Node3D>("Root");
    auto& node = edited.root()->addChild<Node3D>("Speaker");
    auto& silent = node.addComponent<AudioSource>();
    silent.setClip(clip(1.0f));
    silent.play();
    CHECK_FALSE(silent.isPlaying());
    CHECK_FALSE(edited.system<AudioWorld>()->playOneShot(clip(0.1f), Vec3(0.0f)));
}

TEST_CASE_FIXTURE(AudioFixture, "Audio sources: a scene destroyed while playing frees its sounds")
{
    const Ref<AudioClipAsset> sound = clip(1.0f);
    {
        Scene level(services);
        level.setPlaying(true);
        level.createRoot<Node3D>("Level");
        auto& node = level.root()->addChild<Node3D>("Engine");
        auto& motor = node.addComponent<AudioSource>();
        motor.setClip(sound);
        motor.setLoop(true);
        level.advance(kFrame);
        CHECK(motor.isPlaying());
        level.system<AudioWorld>()->playOneShot(sound, Vec3(0.0f));
        std::vector<float> out(kFramesPerTick * kAudioChannels);
        services.audio().read(out);
    }
    // Звуков сцены больше нет: остался только звук фикстуры, то есть тишина.
    CHECK(run(0.1f).total() < kSilence);
}

TEST_CASE("Audio sources: a jump of place is no doppler, a run is")
{
    const Vec3 start{0.0f};
    CHECK(soundVelocity(start, {0.1f, 0.0f, 0.0f}, kFrame).x == doctest::Approx(6.0f));
    // Возрождение в 50 м за кадр - скачок, а не 3000 м/с.
    CHECK(soundVelocity(start, {50.0f, 0.0f, 0.0f}, kFrame) == Vec3(0.0f));
    CHECK(soundVelocity(start, {1.0f, 0.0f, 0.0f}, 0.0f) == Vec3(0.0f));
}
