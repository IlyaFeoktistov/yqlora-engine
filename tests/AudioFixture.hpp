#pragma once

#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AcousticProbes.hpp>
#include <yqlora/audio/AcousticScene.hpp>
#include <yqlora/audio/Acoustics.hpp>
#include <yqlora/audio/AudioClip.hpp>
#include <yqlora/audio/AudioListener.hpp>
#include <yqlora/audio/AudioRuntime.hpp>
#include <yqlora/audio/AudioSettings.hpp>
#include <yqlora/audio/AudioSource.hpp>
#include <yqlora/audio/ProbeBake.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace yqlora::test {

inline constexpr float kFrame = 1.0f / 60.0f;
// Кадров звука движка на кадр игры.
inline constexpr std::size_t kFramesPerTick = kAudioSampleRate / 60;
// Отсчёт ровного звука клипов: тишину от звука отличить легко.
inline constexpr float kLevel = 0.5f;
// Тише этого - тишина.
inline constexpr float kSilence = 1e-4f;

// Сумма модулей отсчётов по каналам за прочитанное и самый громкий отсчёт.
struct Loudness {
    float left = 0.0f;
    float right = 0.0f;
    float peak = 0.0f;
    // Кадров, где хоть один канал звучал.
    std::size_t soundingFrames = 0;

    float total() const
    {
        return left + right;
    }

    void add(const Loudness& other)
    {
        left += other.left;
        right += other.right;
        peak = std::max(peak, other.peak);
        soundingFrames += other.soundingFrames;
    }
};

// Звук движка без устройства: игра идёт, слушатель в начале координат
// смотрит вдоль -Z.
struct AudioFixture {
    AudioFixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        ear = &scene.root()->addChild<Node3D>("Ear");
        ear->addComponent<AudioListener>();
        services.audio().start();
    }

    // Моно-звук на частоте движка, seconds секунд: ровный kLevel или синус
    // частоты hertz с амплитудой kLevel.
    Ref<AudioClipAsset> clip(float seconds, float hertz = 0.0f, float level = kLevel)
    {
        AudioClipData data;
        data.channels = 1;
        data.sampleRate = kAudioSampleRate;
        data.frames = static_cast<std::uint64_t>(seconds * kAudioSampleRate);
        data.samples.resize(data.frames);
        for (std::size_t i = 0; i < data.samples.size(); ++i) {
            const float phase = 2.0f * std::numbers::pi_v<float> * hertz * static_cast<float>(i) / kAudioSampleRate;
            data.samples[i] = hertz > 0.0f ? level * std::sin(phase) : level;
        }

        return Ref<AudioClipAsset>{services.resources().addRuntime(std::move(data))};
    }

    // Источник без playOnStart: звук запускает тест.
    AudioSource& source(const std::string& name, const Vec3& position, Ref<AudioClipAsset> sound)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(position);
        auto& result = node.addComponent<AudioSource>();
        result.setPlayOnStart(false);
        result.setClip(sound);

        return result;
    }

    // Пробы в коробке size с центром в center, запечённые по стенам сцены.
    AcousticProbes& bakedProbes(const Vec3& center, const Vec3& size, float spacing = kDefaultProbeSpacing)
    {
        auto& node = scene.root()->addChild<Node3D>("Probes");
        node.transform().setPosition(center);
        auto& probes = node.addComponent<AcousticProbes>();
        probes.size = size;
        probes.spacing = spacing;
        scene.advance(kFrame);
        const Acoustics& acoustics = services.audio().acoustics();
        PhysicsWorld& physics = *scene.system<PhysicsWorld>();
        const LayerMask layers = AudioSettings{}.occlusionLayers();
        AcousticSceneData geometry = buildAcousticScene(acoustics, [&](const auto& visit) {
            physics.forEachStaticTriangle(layers, visit);
        });
        std::vector<ProbePoint> points = placeProbes(
            acoustics,
            geometry,
            {probes.volume(), probes.spacing, probes.height}
        );
        dropProbesInside(points, physics, layers);
        const std::atomic<bool> cancel{false};
        auto data = bakeAcousticProbes(acoustics, geometry, points, cancel);
        geometry.release();
        REQUIRE(data);
        CHECK(data->probeCount > 0);
        probes.data = Ref<AcousticProbesAsset>{services.resources().addRuntime(std::move(*data))};

        return probes;
    }

    // Кадр игры и его звук.
    Loudness tick()
    {
        scene.advance(kFrame);
        std::vector<float> out(kFramesPerTick * kAudioChannels);
        services.audio().read(out);
        Loudness loudness;
        for (std::size_t frame = 0; frame < kFramesPerTick; ++frame) {
            const float left = std::abs(out[frame * kAudioChannels]);
            const float right = std::abs(out[frame * kAudioChannels + 1]);
            loudness.left += left;
            loudness.right += right;
            loudness.peak = std::max({loudness.peak, left, right});
            loudness.soundingFrames += left > kSilence || right > kSilence ? 1 : 0;
        }

        return loudness;
    }

    Loudness run(float seconds)
    {
        Loudness sum;
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kFrame)); ++i) {
            sum.add(tick());
        }

        return sum;
    }

    EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* ear = nullptr;
};

} // namespace yqlora::test
