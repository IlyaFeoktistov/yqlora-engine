#include "yqlora/audio/AudioSpatialNode.hpp"

#include <miniaudio.h>
#include <phonon.h>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <vector>

namespace yqlora {

namespace {

constexpr std::uint32_t kOutputChannels = 2;
// На сколько отсчётов за отсчёт может сдвинуться задержка, когда источник
// движется: плавно, без щелчков (высота при этом гуляет не больше чем на 5%).
constexpr float kDelaySlew = 0.05f;
constexpr std::size_t kReserveFrames = 16384;

} // namespace

struct AudioSpatialNode::State {
    // Узел графа: ma_node_base первым, чтобы miniaudio видел в нём узел, и
    // обратная ссылка на владельца.
    struct Node {
        ma_node_base base{};
        State* owner = nullptr;
    };

    Node node;
    bool ready = false;
    std::uint32_t inputChannels = 1;
    std::uint32_t frameSize = 0;
    std::uint32_t sampleRate = 0;
    IPLContext context = nullptr;
    IPLHRTF hrtf = nullptr;
    IPLDirectEffect direct = nullptr;
    IPLBinauralEffect binaural = nullptr;
    IPLPanningEffect panning = nullptr;

    // Параметры от главного потока и их копия аудиопотока.
    std::mutex paramsLock;
    SpatialNodeParams pending;
    SpatialNodeParams current;

    // Вход кадрами по каналам, выход - стерео вперемешку.
    std::vector<std::vector<float>> input;
    std::vector<float> output;
    // Рабочие буферы одного кадра.
    std::vector<float> mono;
    std::vector<float> wet;
    std::vector<float> left;
    std::vector<float> right;

    // Линия задержки по скорости звука; растёт один раз, под paramsLock.
    std::vector<float> delayLine;
    std::size_t delayWrite = 0;
    float delaySamples = 0.0f;
    bool delayPrimed = false;

    ~State()
    {
        if (ready) {
            ma_node_uninit(&node.base, nullptr);
        }
        if (direct) {
            iplDirectEffectRelease(&direct);
        }
        if (binaural) {
            iplBinauralEffectRelease(&binaural);
        }
        if (panning) {
            iplPanningEffectRelease(&panning);
        }
    }

    float delayed(float sample)
    {
        const std::size_t size = delayLine.size();
        delayLine[delayWrite] = sample;
        const float target = std::clamp(
            current.delay * static_cast<float>(sampleRate),
            0.0f,
            static_cast<float>(size - 2)
        );
        if (!delayPrimed) {
            delaySamples = target;
            delayPrimed = true;
        }
        delaySamples += std::clamp(target - delaySamples, -kDelaySlew, kDelaySlew);
        const float position = static_cast<float>(delayWrite) - delaySamples + static_cast<float>(size);
        const auto first = static_cast<std::size_t>(position) % size;
        const std::size_t second = (first + 1) % size;
        const float t = position - std::floor(position);
        delayWrite = (delayWrite + 1) % size;

        return delayLine[first] + (delayLine[second] - delayLine[first]) * t;
    }

    // Один кадр Steam Audio: первые frameSize отсчётов input - в конец output.
    void processFrame()
    {
        {
            std::unique_lock lock(paramsLock, std::try_to_lock);
            if (lock.owns_lock()) {
                current = pending;
            }
        }
        const std::uint32_t n = frameSize;
        for (std::uint32_t i = 0; i < n; ++i) {
            float sum = 0.0f;
            for (std::uint32_t channel = 0; channel < inputChannels; ++channel) {
                sum += input[channel][i];
            }
            mono[i] = sum / static_cast<float>(inputChannels);
        }
        const float spatial = std::clamp(current.spatial, 0.0f, 1.0f);
        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
        if (spatial > 0.0f) {
            float* monoData = mono.data();
            float* wetData = wet.data();
            IPLAudioBuffer monoBuffer{1, static_cast<IPLint32>(n), &monoData};
            IPLAudioBuffer wetBuffer{1, static_cast<IPLint32>(n), &wetData};
            IPLDirectEffectParams params{};
            params.flags = static_cast<IPLDirectEffectFlags>(
                IPL_DIRECTEFFECTFLAGS_APPLYAIRABSORPTION | IPL_DIRECTEFFECTFLAGS_APPLYOCCLUSION
                | IPL_DIRECTEFFECTFLAGS_APPLYTRANSMISSION
            );
            params.transmissionType = IPL_TRANSMISSIONTYPE_FREQDEPENDENT;
            std::copy(current.air.begin(), current.air.end(), params.airAbsorption);
            params.occlusion = current.occlusion;
            std::copy(current.transmission.begin(), current.transmission.end(), params.transmission);
            iplDirectEffectApply(direct, &params, &monoBuffer, &wetBuffer);
            if (current.delay > 0.0f && !delayLine.empty()) {
                for (std::uint32_t i = 0; i < n; ++i) {
                    wet[i] = delayed(wet[i]);
                }
            }
            float* outData[kOutputChannels] = {left.data(), right.data()};
            IPLAudioBuffer outBuffer{static_cast<IPLint32>(kOutputChannels), static_cast<IPLint32>(n), outData};
            Vec3 direction = current.direction;
            if (glm::length(direction) < math::kEpsilon) {
                direction = {0.0f, 0.0f, -1.0f};
            }
            const IPLVector3 toSource{direction.x, direction.y, direction.z};
            if (current.binaural && hrtf) {
                IPLBinauralEffectParams binauralParams{};
                binauralParams.direction = toSource;
                binauralParams.interpolation = IPL_HRTFINTERPOLATION_NEAREST;
                binauralParams.spatialBlend = 1.0f;
                binauralParams.hrtf = hrtf;
                iplBinauralEffectApply(binaural, &binauralParams, &wetBuffer, &outBuffer);
            } else {
                IPLPanningEffectParams panningParams{toSource};
                iplPanningEffectApply(panning, &panningParams, &wetBuffer, &outBuffer);
            }
            for (std::uint32_t i = 0; i < n; ++i) {
                left[i] *= spatial;
                right[i] *= spatial;
            }
        }
        // Исходный звук: моно - в оба уха, стерео - как есть.
        const float dry = 1.0f - spatial;
        const std::size_t base = output.size();
        output.resize(base + static_cast<std::size_t>(n) * kOutputChannels);
        for (std::uint32_t i = 0; i < n; ++i) {
            const float dryLeft = input[0][i];
            const float dryRight = input[inputChannels > 1 ? 1 : 0][i];
            output[base + i * kOutputChannels] = left[i] + dryLeft * dry;
            output[base + i * kOutputChannels + 1] = right[i] + dryRight * dry;
        }
        for (auto& channel : input) {
            channel.erase(channel.begin(), channel.begin() + n);
        }
    }
};

namespace {

void processSpatial(
    ma_node* node,
    const float** framesIn,
    ma_uint32* frameCountIn,
    float** framesOut,
    ma_uint32* frameCountOut
)
{
    auto& state = *static_cast<AudioSpatialNode::State::Node*>(node)->owner;
    const float* in = framesIn[0];
    for (ma_uint32 frame = 0; frame < *frameCountIn; ++frame) {
        for (std::uint32_t channel = 0; channel < state.inputChannels; ++channel) {
            state.input[channel].push_back(in[frame * state.inputChannels + channel]);
        }
    }
    while (state.input[0].size() >= state.frameSize) {
        state.processFrame();
    }
    const std::size_t wanted = static_cast<std::size_t>(*frameCountOut) * kOutputChannels;
    const std::size_t available = std::min(wanted, state.output.size());
    std::copy_n(state.output.begin(), available, framesOut[0]);
    std::fill(framesOut[0] + available, framesOut[0] + wanted, 0.0f);
    state.output.erase(state.output.begin(), state.output.begin() + static_cast<std::ptrdiff_t>(available));
}

const ma_node_vtable kSpatialVtable = {processSpatial, nullptr, 1, 1, 0};

} // namespace

AudioSpatialNode::AudioSpatialNode(ma_engine& engine, const Acoustics& acoustics, std::uint32_t inputChannels)
    : m_state(std::make_unique<State>())
{
    State& state = *m_state;
    state.node.owner = &state;
    if (!acoustics.ready() || inputChannels == 0) {
        return;
    }
    state.inputChannels = std::min<std::uint32_t>(inputChannels, kOutputChannels);
    state.frameSize = static_cast<std::uint32_t>(acoustics.frameSize());
    state.sampleRate = acoustics.sampleRate();
    state.context = acoustics.context();
    state.hrtf = acoustics.hrtf();
    IPLAudioSettings audio{static_cast<IPLint32>(state.sampleRate), static_cast<IPLint32>(state.frameSize)};
    IPLDirectEffectSettings directSettings{1};
    IPLBinauralEffectSettings binauralSettings{state.hrtf};
    IPLPanningEffectSettings panningSettings{};
    panningSettings.speakerLayout.type = IPL_SPEAKERLAYOUTTYPE_STEREO;
    if (iplDirectEffectCreate(state.context, &audio, &directSettings, &state.direct) != IPL_STATUS_SUCCESS
        || iplBinauralEffectCreate(state.context, &audio, &binauralSettings, &state.binaural) != IPL_STATUS_SUCCESS
        || iplPanningEffectCreate(state.context, &audio, &panningSettings, &state.panning) != IPL_STATUS_SUCCESS) {
        return;
    }
    state.input.assign(state.inputChannels, {});
    // Запас под самый длинный кусок, который просит устройство: в
    // аудиопотоке память не выделяется.
    for (auto& channel : state.input) {
        channel.reserve(kReserveFrames);
    }
    state.output.reserve(kReserveFrames * kOutputChannels);
    // Кадр тишины наперёд: выход всегда есть, задержка - ровно один кадр.
    state.output.assign(static_cast<std::size_t>(state.frameSize) * kOutputChannels, 0.0f);
    state.mono.resize(state.frameSize);
    state.wet.resize(state.frameSize);
    state.left.resize(state.frameSize);
    state.right.resize(state.frameSize);

    const ma_uint32 inChannels = state.inputChannels;
    const ma_uint32 outChannels = kOutputChannels;
    ma_node_config config = ma_node_config_init();
    config.vtable = &kSpatialVtable;
    config.pInputChannels = &inChannels;
    config.pOutputChannels = &outChannels;
    state.ready = ma_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &state.node.base) == MA_SUCCESS;
}

AudioSpatialNode::~AudioSpatialNode() = default;

bool AudioSpatialNode::valid() const
{
    return m_state->ready;
}

void* AudioSpatialNode::node()
{
    return &m_state->node.base;
}

void AudioSpatialNode::setParams(const SpatialNodeParams& params)
{
    State& state = *m_state;
    std::lock_guard lock(state.paramsLock);
    if (params.delay > 0.0f && state.delayLine.empty()) {
        state.delayLine.assign(
            static_cast<std::size_t>(kMaxSoundDelay * static_cast<float>(state.sampleRate)) + state.frameSize,
            0.0f
        );
    }
    state.pending = params;
}

} // namespace yqlora
