#include "yqlora/audio/AudioEffectNode.hpp"

#include <miniaudio.h>
// Реверберация из дополнений miniaudio (verblib, по Freeverb); реализация
// собирается в Miniaudio.cpp.
#include <extras/nodes/ma_reverb_node/ma_reverb_node.h>

#include <algorithm>
#include <atomic>
#include <cmath>

namespace yqlora {

namespace {

// Порядок фильтров: второй - срез на 12 дБ на октаву, мягко и без звона.
constexpr ma_uint32 kFilterOrder = 2;

struct Format {
    ma_uint32 channels = 0;
    ma_uint32 sampleRate = 0;
};

Format formatOf(ma_engine& engine)
{
    return {ma_engine_get_channels(&engine), ma_engine_get_sample_rate(&engine)};
}

class LowPassNode final : public AudioEffectNode {
public:
    LowPassNode(ma_engine& engine, const AudioEffect& effect)
        : m_format(formatOf(engine))
    {
        const ma_lpf_node_config
            config = ma_lpf_node_config_init(m_format.channels, m_format.sampleRate, effect.cutoff, kFilterOrder);
        m_ready = ma_lpf_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &m_node) == MA_SUCCESS;
    }

    ~LowPassNode() override
    {
        if (m_ready) {
            ma_lpf_node_uninit(&m_node, nullptr);
        }
    }

    bool ready() const
    {
        return m_ready;
    }

    void* node() override
    {
        return &m_node;
    }

    bool update(const AudioEffect& effect) override
    {
        const ma_lpf_config config = ma_lpf_config_init(
            ma_format_f32,
            m_format.channels,
            m_format.sampleRate,
            effect.cutoff,
            kFilterOrder
        );

        return ma_lpf_node_reinit(&config, &m_node) == MA_SUCCESS;
    }

private:
    Format m_format;
    ma_lpf_node m_node{};
    bool m_ready = false;
};

class HighPassNode final : public AudioEffectNode {
public:
    HighPassNode(ma_engine& engine, const AudioEffect& effect)
        : m_format(formatOf(engine))
    {
        const ma_hpf_node_config
            config = ma_hpf_node_config_init(m_format.channels, m_format.sampleRate, effect.cutoff, kFilterOrder);
        m_ready = ma_hpf_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &m_node) == MA_SUCCESS;
    }

    ~HighPassNode() override
    {
        if (m_ready) {
            ma_hpf_node_uninit(&m_node, nullptr);
        }
    }

    bool ready() const
    {
        return m_ready;
    }

    void* node() override
    {
        return &m_node;
    }

    bool update(const AudioEffect& effect) override
    {
        const ma_hpf_config config = ma_hpf_config_init(
            ma_format_f32,
            m_format.channels,
            m_format.sampleRate,
            effect.cutoff,
            kFilterOrder
        );

        return ma_hpf_node_reinit(&config, &m_node) == MA_SUCCESS;
    }

private:
    Format m_format;
    ma_hpf_node m_node{};
    bool m_ready = false;
};

class DelayNode final : public AudioEffectNode {
public:
    DelayNode(ma_engine& engine, const AudioEffect& effect)
        : m_frames(framesOf(engine, effect.delay))
    {
        const Format format = formatOf(engine);
        const ma_delay_node_config
            config = ma_delay_node_config_init(format.channels, format.sampleRate, m_frames, effect.feedback);
        m_ready = ma_delay_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &m_node) == MA_SUCCESS;
        m_sampleRate = format.sampleRate;
        if (m_ready) {
            update(effect);
        }
    }

    ~DelayNode() override
    {
        if (m_ready) {
            ma_delay_node_uninit(&m_node, nullptr);
        }
    }

    bool ready() const
    {
        return m_ready;
    }

    void* node() override
    {
        return &m_node;
    }

    bool update(const AudioEffect& effect) override
    {
        if (framesOf(m_sampleRate, effect.delay) != m_frames) {
            return false;
        }
        ma_delay_node_set_wet(&m_node, effect.wet);
        ma_delay_node_set_dry(&m_node, 1.0f);
        ma_delay_node_set_decay(&m_node, effect.feedback);

        return true;
    }

private:
    // Задержка в кадрах, не меньше одного: miniaudio не принимает нулевую.
    static ma_uint32 framesOf(ma_uint32 sampleRate, float seconds)
    {
        return std::max<ma_uint32>(1, static_cast<ma_uint32>(std::lround(seconds * static_cast<float>(sampleRate))));
    }

    static ma_uint32 framesOf(ma_engine& engine, float seconds)
    {
        return framesOf(ma_engine_get_sample_rate(&engine), seconds);
    }

    ma_uint32 m_frames = 0;
    ma_uint32 m_sampleRate = 0;
    ma_delay_node m_node{};
    bool m_ready = false;
};

class ReverbNode final : public AudioEffectNode {
public:
    ReverbNode(ma_engine& engine, const AudioEffect& effect)
    {
        const Format format = formatOf(engine);
        ma_reverb_node_config config = ma_reverb_node_config_init(format.channels, format.sampleRate);
        config.roomSize = effect.roomSize;
        config.damping = effect.damping;
        config.width = effect.width;
        // verblib множит wet и dry на свои шкалы: так wet 1 - полный отзвук,
        // а исходный звук идёт как есть.
        config.wetVolume = effect.wet / verblib_scalewet;
        config.dryVolume = 1.0f / verblib_scaledry;
        m_ready = ma_reverb_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &m_node) == MA_SUCCESS;
    }

    ~ReverbNode() override
    {
        if (m_ready) {
            ma_reverb_node_uninit(&m_node, nullptr);
        }
    }

    bool ready() const
    {
        return m_ready;
    }

    void* node() override
    {
        return &m_node;
    }

    bool update(const AudioEffect& effect) override
    {
        verblib_set_room_size(&m_node.reverb, effect.roomSize);
        verblib_set_damping(&m_node.reverb, effect.damping);
        verblib_set_width(&m_node.reverb, effect.width);
        verblib_set_wet(&m_node.reverb, effect.wet / verblib_scalewet);

        return true;
    }

private:
    ma_reverb_node m_node{};
    bool m_ready = false;
};

// Лимитер: громкость каждого кадра не выше ceiling. Пик сверх потолка
// снижает усиление сразу, а назад оно возвращается за release секунд,
// поэтому громкость не дёргается от отсчёта к отсчёту. Узел пишется сам:
// в miniaudio его нет.
struct LimiterState {
    ma_node_base base{};
    std::atomic<float> ceiling{kDefaultCeiling};
    // Доля пути к полному усилению за кадр, из release и частоты.
    std::atomic<float> recovery{1.0f};
    float gain = 1.0f;
    ma_uint32 channels = 0;
};

void processLimiter(
    ma_node* node,
    const float** framesIn,
    ma_uint32* /*frameCountIn*/,
    float** framesOut,
    ma_uint32* frameCountOut
)
{
    auto* state = static_cast<LimiterState*>(node);
    const float ceiling = state->ceiling.load(std::memory_order_relaxed);
    const float recovery = state->recovery.load(std::memory_order_relaxed);
    const float* in = framesIn[0];
    float* out = framesOut[0];
    for (ma_uint32 frame = 0; frame < *frameCountOut; ++frame) {
        float peak = 0.0f;
        for (ma_uint32 channel = 0; channel < state->channels; ++channel) {
            peak = std::max(peak, std::abs(in[frame * state->channels + channel]));
        }
        const float target = peak > ceiling ? ceiling / peak : 1.0f;
        state->gain = target < state->gain ? target : state->gain + (target - state->gain) * recovery;
        for (ma_uint32 channel = 0; channel < state->channels; ++channel) {
            out[frame * state->channels + channel] = in[frame * state->channels + channel] * state->gain;
        }
    }
}

const ma_node_vtable kLimiterVtable = {processLimiter, nullptr, 1, 1, 0};

class LimiterNode final : public AudioEffectNode {
public:
    LimiterNode(ma_engine& engine, const AudioEffect& effect)
        : m_sampleRate(ma_engine_get_sample_rate(&engine))
    {
        m_state.channels = ma_engine_get_channels(&engine);
        ma_node_config config = ma_node_config_init();
        config.vtable = &kLimiterVtable;
        config.pInputChannels = &m_state.channels;
        config.pOutputChannels = &m_state.channels;
        m_ready = ma_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &m_state.base) == MA_SUCCESS;
        update(effect);
    }

    ~LimiterNode() override
    {
        if (m_ready) {
            ma_node_uninit(&m_state.base, nullptr);
        }
    }

    bool ready() const
    {
        return m_ready;
    }

    void* node() override
    {
        return &m_state.base;
    }

    bool update(const AudioEffect& effect) override
    {
        m_state.ceiling.store(std::clamp(effect.ceiling, 0.0f, 1.0f), std::memory_order_relaxed);
        const float frames = std::max(effect.release, 0.0f) * static_cast<float>(m_sampleRate);
        m_state.recovery.store(frames > 1.0f ? 1.0f - std::exp(-1.0f / frames) : 1.0f, std::memory_order_relaxed);

        return true;
    }

private:
    ma_uint32 m_sampleRate = 0;
    LimiterState m_state;
    bool m_ready = false;
};

template <typename Node>
std::unique_ptr<AudioEffectNode> make(ma_engine& engine, const AudioEffect& effect)
{
    auto node = std::make_unique<Node>(engine, effect);

    return node->ready() ? std::move(node) : nullptr;
}

} // namespace

std::unique_ptr<AudioEffectNode> makeAudioEffectNode(ma_engine& engine, const AudioEffect& effect)
{
    switch (effect.type) {
    case AudioEffectType::LowPass: return make<LowPassNode>(engine, effect);
    case AudioEffectType::HighPass: return make<HighPassNode>(engine, effect);
    case AudioEffectType::Delay: return make<DelayNode>(engine, effect);
    case AudioEffectType::Reverb: return make<ReverbNode>(engine, effect);
    case AudioEffectType::Limiter: return make<LimiterNode>(engine, effect);
    }

    return nullptr;
}

} // namespace yqlora
