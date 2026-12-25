#include "yqlora/audio/AudioSpatialNode.hpp"

#include "yqlora/audio/AudioFrameQueue.hpp"

#include <miniaudio.h>
#include <phonon.h>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <vector>

namespace yqlora {

namespace {

constexpr std::uint32_t kOutputChannels = 2;
// Второй выход - доля звука в отзвук слушателя, моно.
constexpr std::uint32_t kSendChannels = 1;
constexpr std::uint32_t kSendBus = 1;
// На сколько отсчётов за отсчёт может сдвинуться задержка, когда источник
// движется: плавно, без щелчков (высота при этом гуляет не больше чем на 5%).
constexpr float kDelaySlew = 0.05f;
// Порядок амбисоники направлений обхода: четыре коэффициента.
constexpr IPLint32 kAroundOrder = 1;
static_assert((kAroundOrder + 1) * (kAroundOrder + 1) == static_cast<IPLint32>(kAroundChannels));

IPLVector3 toIpl(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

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
    IPLPathEffect path = nullptr;

    // Параметры от главного потока и их копия аудиопотока.
    std::mutex paramsLock;
    SpatialNodeParams pending;
    SpatialNodeParams current;

    AudioFrameQueue queue;
    // Рабочие буферы одного кадра.
    std::vector<float> mono;
    std::vector<float> wet;
    std::vector<float> left;
    std::vector<float> right;
    std::vector<float> aroundLeft;
    std::vector<float> aroundRight;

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
        if (path) {
            iplPathEffectRelease(&path);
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

    // Звук, обошедший препятствия, - поверх прямого в left и right.
    void applyAround()
    {
        const std::uint32_t n = frameSize;
        float* monoData = mono.data();
        IPLAudioBuffer monoBuffer{1, static_cast<IPLint32>(n), &monoData};
        float* outData[kOutputChannels] = {aroundLeft.data(), aroundRight.data()};
        IPLAudioBuffer outBuffer{static_cast<IPLint32>(kOutputChannels), static_cast<IPLint32>(n), outData};
        IPLPathEffectParams params{};
        std::copy(current.around.eq.begin(), current.around.eq.end(), params.eqCoeffs);
        params.shCoeffs = current.around.directions.data();
        params.order = kAroundOrder;
        params.binaural = current.binaural && hrtf ? IPL_TRUE : IPL_FALSE;
        params.hrtf = hrtf;
        const AudioEar& ear = current.ear;
        params.listener = {toIpl(ear.right), toIpl(ear.up), toIpl(ear.forward), toIpl(ear.position)};
        iplPathEffectApply(path, &params, &monoBuffer, &outBuffer);
        for (std::uint32_t i = 0; i < n; ++i) {
            left[i] += aroundLeft[i];
            right[i] += aroundRight[i];
        }
    }

    // Один кадр Steam Audio: очередной кадр входа очереди - в её выход.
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
                sum += queue.input(channel)[i];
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
            if (current.around.found && path) {
                applyAround();
            }
            for (std::uint32_t i = 0; i < n; ++i) {
                left[i] *= spatial;
                right[i] *= spatial;
            }
        }
        // Исходный звук: моно - в оба уха, стерео - как есть.
        const float dry = 1.0f - spatial;
        const float* dryLeft = queue.input(0);
        const float* dryRight = queue.input(inputChannels > 1 ? 1 : 0);
        float* out = queue.appendOutput();
        for (std::uint32_t i = 0; i < n; ++i) {
            out[i * kOutputChannels] = left[i] + dryLeft[i] * dry;
            out[i * kOutputChannels + 1] = right[i] + dryRight[i] * dry;
        }
        queue.finishFrame();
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
    // Доля в отзвук - сразу, без очереди: отзвук считает кадрами сам.
    const float send = std::clamp(state.current.spatial, 0.0f, 1.0f) * std::clamp(state.current.reverbSend, 0.0f, 1.0f);
    for (ma_uint32 frame = 0; frame < *frameCountOut; ++frame) {
        float sum = 0.0f;
        if (frame < *frameCountIn) {
            for (std::uint32_t channel = 0; channel < state.inputChannels; ++channel) {
                sum += in[frame * state.inputChannels + channel];
            }
        }
        framesOut[kSendBus][frame] = sum / static_cast<float>(state.inputChannels) * send;
    }
    state.queue.push(in, *frameCountIn);
    while (state.queue.hasFrame()) {
        state.processFrame();
    }
    state.queue.pop(framesOut[0], *frameCountOut);
}

const ma_node_vtable kSpatialVtable = {processSpatial, nullptr, 1, 2, 0};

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
    IPLPathEffectSettings pathSettings{};
    pathSettings.maxOrder = kAroundOrder;
    pathSettings.spatialize = IPL_TRUE;
    pathSettings.speakerLayout.type = IPL_SPEAKERLAYOUTTYPE_STEREO;
    pathSettings.hrtf = state.hrtf;
    // Без эффекта пути звук идёт только прямой: обход - не повод молчать.
    if (iplPathEffectCreate(state.context, &audio, &pathSettings, &state.path) != IPL_STATUS_SUCCESS) {
        state.path = nullptr;
    }
    state.queue = AudioFrameQueue(state.inputChannels, kOutputChannels, state.frameSize);
    state.mono.resize(state.frameSize);
    state.wet.resize(state.frameSize);
    state.left.resize(state.frameSize);
    state.right.resize(state.frameSize);
    state.aroundLeft.resize(state.frameSize);
    state.aroundRight.resize(state.frameSize);

    const ma_uint32 inChannels = state.inputChannels;
    const ma_uint32 outChannels[] = {kOutputChannels, kSendChannels};
    ma_node_config config = ma_node_config_init();
    config.vtable = &kSpatialVtable;
    config.pInputChannels = &inChannels;
    config.pOutputChannels = outChannels;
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
