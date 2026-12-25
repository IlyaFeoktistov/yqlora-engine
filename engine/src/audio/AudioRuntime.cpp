#include "yqlora/audio/AudioRuntime.hpp"

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AudioMixer.hpp"
#include "yqlora/core/Log.hpp"

#include <miniaudio.h>

#include <algorithm>

namespace yqlora {

struct AudioRuntime::State {
    ma_engine engine{};
    AudioOutput output = AudioOutput::None;
    // Шины держат узлы графа движка: уходят раньше него.
    std::unique_ptr<AudioMixer> mixer;
    std::unique_ptr<Acoustics> acoustics;
    // ma_engine_init прошёл: иначе снимать нечего.
    bool initialized = false;

    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;

    ~State()
    {
        mixer.reset();
        acoustics.reset();
        if (initialized) {
            ma_engine_uninit(&engine);
        }
    }
};

namespace {

ma_engine_config engineConfig(bool withDevice)
{
    ma_engine_config config = ma_engine_config_init();
    config.channels = kAudioChannels;
    config.sampleRate = kAudioSampleRate;
    config.noDevice = withDevice ? MA_FALSE : MA_TRUE;

    return config;
}

} // namespace

AudioRuntime::AudioRuntime() = default;

AudioRuntime::~AudioRuntime() = default;

void AudioRuntime::setOutput(AudioOutput output)
{
    m_wanted = output;
}

void AudioRuntime::start()
{
    if (m_state) {
        return;
    }
    auto state = std::make_unique<State>();
    bool ready = false;
    if (m_wanted == AudioOutput::Device) {
        const ma_engine_config config = engineConfig(true);
        ready = ma_engine_init(&config, &state->engine) == MA_SUCCESS;
        if (ready) {
            state->output = AudioOutput::Device;
        } else {
            log::warn("No audio output device: the game runs without sound");
        }
    }
    if (!ready) {
        const ma_engine_config config = engineConfig(false);
        if (ma_engine_init(&config, &state->engine) != MA_SUCCESS) {
            log::error("The audio engine did not start");

            return;
        }
    }
    state->initialized = true;
    state->mixer = std::make_unique<AudioMixer>(state->engine);
    state->acoustics = std::make_unique<Acoustics>(kAudioSampleRate);
    m_state = std::move(state);
    setMuted(m_muted);
    setPaused(m_paused);
}

AudioOutput AudioRuntime::output() const
{
    return m_state ? m_state->output : AudioOutput::None;
}

void AudioRuntime::read(std::span<float> out)
{
    start();
    if (!m_state || m_state->output != AudioOutput::None) {
        return;
    }
    if (m_paused) {
        std::ranges::fill(out, 0.0f);

        return;
    }
    ma_engine_read_pcm_frames(&m_state->engine, out.data(), out.size() / kAudioChannels, nullptr);
}

void AudioRuntime::setMuted(bool muted)
{
    m_muted = muted;
    if (m_state) {
        ma_engine_set_volume(&m_state->engine, muted ? 0.0f : 1.0f);
    }
}

void AudioRuntime::setPaused(bool paused)
{
    m_paused = paused;
    if (m_state && m_state->output == AudioOutput::Device) {
        // Стоящее устройство не просит звук: звуки замирают на своих местах.
        if (paused) {
            ma_engine_stop(&m_state->engine);
        } else {
            ma_engine_start(&m_state->engine);
        }
    }
}

ma_engine& AudioRuntime::engine()
{
    start();

    return m_state->engine;
}

const Acoustics& AudioRuntime::acoustics()
{
    start();

    return *m_state->acoustics;
}

AudioMixer& AudioRuntime::mixer()
{
    start();

    return *m_state->mixer;
}

} // namespace yqlora
