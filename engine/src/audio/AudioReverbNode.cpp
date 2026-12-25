#include "yqlora/audio/AudioReverbNode.hpp"

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AudioFrameQueue.hpp"

#include <miniaudio.h>
#include <phonon.h>

#include <algorithm>
#include <iterator>
#include <mutex>
#include <vector>

namespace yqlora {

namespace {

constexpr std::uint32_t kInputChannels = 1;
constexpr std::uint32_t kOutputChannels = 2;
// Амбисоника первого порядка, как у симуляции.
constexpr int kOrder = 1;
constexpr int kAmbisonicChannels = (kOrder + 1) * (kOrder + 1);

IPLVector3 toIpl(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

} // namespace

struct AudioReverbNode::State {
    struct Node {
        ma_node_base base{};
        State* owner = nullptr;
    };

    Node node;
    bool ready = false;
    std::uint32_t frameSize = 0;
    IPLHRTF hrtf = nullptr;
    IPLReflectionEffect reflection = nullptr;
    IPLAmbisonicsDecodeEffect decode = nullptr;

    std::mutex paramsLock;
    ReverbNodeParams pending;
    ReverbNodeParams current;

    AudioFrameQueue queue;
    std::vector<std::vector<float>> ambisonics;
    std::vector<float> left;
    std::vector<float> right;

    ~State()
    {
        if (ready) {
            ma_node_uninit(&node.base, nullptr);
        }
        if (reflection) {
            iplReflectionEffectRelease(&reflection);
        }
        if (decode) {
            iplAmbisonicsDecodeEffectRelease(&decode);
        }
    }

    void processFrame()
    {
        {
            std::unique_lock lock(paramsLock, std::try_to_lock);
            if (lock.owns_lock()) {
                current = pending;
            }
        }
        const std::uint32_t n = frameSize;
        float* out = queue.appendOutput();
        if (!current.response.ir) {
            std::fill(out, out + static_cast<std::size_t>(n) * kOutputChannels, 0.0f);
            queue.finishFrame();

            return;
        }
        float* inData = const_cast<float*>(queue.input(0));
        IPLAudioBuffer in{1, static_cast<IPLint32>(n), &inData};
        float* ambisonicData[kAmbisonicChannels];
        for (int channel = 0; channel < kAmbisonicChannels; ++channel) {
            ambisonicData[channel] = ambisonics[static_cast<std::size_t>(channel)].data();
        }
        IPLAudioBuffer field{kAmbisonicChannels, static_cast<IPLint32>(n), ambisonicData};
        IPLReflectionEffectParams params{};
        params.type = IPL_REFLECTIONEFFECTTYPE_HYBRID;
        params.ir = static_cast<IPLReflectionEffectIR>(current.response.ir);
        params.numChannels = std::min(current.response.channels, kAmbisonicChannels);
        params.irSize = current.response.irSize;
        std::copy(std::begin(current.response.reverbTimes), std::end(current.response.reverbTimes), params.reverbTimes);
        std::copy(std::begin(current.response.eq), std::end(current.response.eq), params.eq);
        params.delay = current.response.delay;
        iplReflectionEffectApply(reflection, &params, &in, &field, nullptr);

        float* stereoData[kOutputChannels] = {left.data(), right.data()};
        IPLAudioBuffer stereo{static_cast<IPLint32>(kOutputChannels), static_cast<IPLint32>(n), stereoData};
        IPLAmbisonicsDecodeEffectParams decodeParams{};
        decodeParams.order = kOrder;
        decodeParams.hrtf = hrtf;
        const AudioEar& ear = current.ear;
        decodeParams.orientation = {toIpl(ear.right), toIpl(ear.up), toIpl(ear.forward), toIpl(ear.position)};
        decodeParams.binaural = current.binaural ? IPL_TRUE : IPL_FALSE;
        iplAmbisonicsDecodeEffectApply(decode, &decodeParams, &field, &stereo);
        for (std::uint32_t i = 0; i < n; ++i) {
            out[i * kOutputChannels] = left[i];
            out[i * kOutputChannels + 1] = right[i];
        }
        queue.finishFrame();
    }
};

namespace {

void processReverb(
    ma_node* node,
    const float** framesIn,
    ma_uint32* frameCountIn,
    float** framesOut,
    ma_uint32* frameCountOut
)
{
    auto& state = *static_cast<AudioReverbNode::State::Node*>(node)->owner;
    // Без входа (звуки умолкли) хвост доигрывает на тишине.
    if (framesIn && framesIn[0] && *frameCountIn > 0) {
        state.queue.push(framesIn[0], *frameCountIn);
    } else {
        static const std::vector<float> silence(AudioFrameQueue::kReserveFrames, 0.0f);
        state.queue.push(silence.data(), std::min<ma_uint32>(*frameCountOut, AudioFrameQueue::kReserveFrames));
    }
    while (state.queue.hasFrame()) {
        state.processFrame();
    }
    state.queue.pop(framesOut[0], *frameCountOut);
}

const ma_node_vtable kReverbVtable = {
    processReverb,
    nullptr,
    1,
    1,
    MA_NODE_FLAG_CONTINUOUS_PROCESSING | MA_NODE_FLAG_ALLOW_NULL_INPUT,
};

} // namespace

AudioReverbNode::AudioReverbNode(ma_engine& engine, const Acoustics& acoustics)
    : m_state(std::make_unique<State>())
{
    State& state = *m_state;
    state.node.owner = &state;
    if (!acoustics.ready()) {
        return;
    }
    state.frameSize = static_cast<std::uint32_t>(acoustics.frameSize());
    state.hrtf = acoustics.hrtf();
    IPLAudioSettings audio{static_cast<IPLint32>(acoustics.sampleRate()), static_cast<IPLint32>(state.frameSize)};
    IPLReflectionEffectSettings reflection{};
    reflection.type = IPL_REFLECTIONEFFECTTYPE_HYBRID;
    reflection.irSize = static_cast<IPLint32>(kReverbDuration * static_cast<float>(acoustics.sampleRate()));
    reflection.numChannels = kAmbisonicChannels;
    IPLAmbisonicsDecodeEffectSettings decode{};
    decode.speakerLayout.type = IPL_SPEAKERLAYOUTTYPE_STEREO;
    decode.hrtf = state.hrtf;
    decode.maxOrder = kOrder;
    if (iplReflectionEffectCreate(acoustics.context(), &audio, &reflection, &state.reflection) != IPL_STATUS_SUCCESS
        || iplAmbisonicsDecodeEffectCreate(acoustics.context(), &audio, &decode, &state.decode) != IPL_STATUS_SUCCESS) {
        return;
    }
    state.queue = AudioFrameQueue(kInputChannels, kOutputChannels, state.frameSize);
    state.ambisonics.assign(kAmbisonicChannels, std::vector<float>(state.frameSize));
    state.left.resize(state.frameSize);
    state.right.resize(state.frameSize);
    const ma_uint32 inChannels = kInputChannels;
    const ma_uint32 outChannels = kOutputChannels;
    ma_node_config config = ma_node_config_init();
    config.vtable = &kReverbVtable;
    config.pInputChannels = &inChannels;
    config.pOutputChannels = &outChannels;
    state.ready = ma_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &state.node.base) == MA_SUCCESS;
}

AudioReverbNode::~AudioReverbNode() = default;

bool AudioReverbNode::valid() const
{
    return m_state->ready;
}

void* AudioReverbNode::node()
{
    return &m_state->node.base;
}

void AudioReverbNode::setParams(const ReverbNodeParams& params)
{
    std::lock_guard lock(m_state->paramsLock);
    m_state->pending = params;
}

} // namespace yqlora
