#include "yqlora/audio/AudioReverbNode.hpp"

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AudioDelayLine.hpp"
#include "yqlora/audio/AudioFrameQueue.hpp"
#include "yqlora/audio/SpatialSound.hpp"

#include <miniaudio.h>
#include <phonon.h>

#include <algorithm>
#include <cmath>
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

// Полосы Steam Audio: низкие, средние, высокие.
constexpr int kLowBand = 0;
constexpr int kMidBand = 1;
constexpr int kHighBand = 2;
// Высокие при damping 1 гаснут во столько раз быстрее средних, не мгновенно.
constexpr float kMinHighDecayShare = 0.1f;
// Эхо считается умолкшим, когда повтор тише в столько раз (-60 дБ).
constexpr float kEchoSilence = 0.001f;
// Путь до стен и обратно.
constexpr float kRoomRoundTrip = 2.0f;

IPLVector3 toIpl(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

// Через сколько секунд после звука начинается хвост зоны: путь до стен и обратно.
float roomDelaySeconds(float roomSize)
{
    return roomSize * kRoomRoundTrip / kSpeedOfSound;
}

// Сколько секунд звучит эхо после последнего входа.
float echoTail(const ReverbPreset& zone)
{
    if (zone.echoFeedback <= 0.0f) {
        return zone.echoDelay;
    }

    return zone.echoDelay * (1.0f + std::log(kEchoSilence) / std::log(zone.echoFeedback));
}

// Значение, плавно идущее к цели за кадр: громкость или длина задержки
// меняется по отсчётам, без ступеньки на границе кадра.
struct Ramp {
    float value = 0.0f;
    float target = 0.0f;
    float step = 0.0f;
    std::uint32_t left = 0;

    void start(float to, std::uint32_t frames)
    {
        target = to;
        left = frames;
        step = (target - value) / static_cast<float>(frames);
    }

    float next()
    {
        // Последний шаг - ровно в цель, без накопленной ошибки.
        if (left > 0 && --left == 0) {
            value = target;
        } else {
            value += step;
        }

        return value;
    }
};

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
    IPLReflectionEffect zoneReverb = nullptr;
    IPLAmbisonicsDecodeEffect decode = nullptr;
    float sampleRate = 0.0f;

    std::mutex paramsLock;
    ReverbNodeParams pending;
    ReverbNodeParams current;

    AudioFrameQueue queue;
    std::vector<std::vector<float>> ambisonics;
    std::vector<std::vector<float>> zoneAmbisonics;
    std::vector<float> computedInput;
    std::vector<float> zoneInput;
    std::vector<float> echo;
    std::vector<float> left;
    std::vector<float> right;

    // Задержка до хвоста зоны и эхо.
    AudioDelayLine roomDelay;
    AudioDelayLine echoDelay;
    Ramp computedGain{1.0f};
    Ramp zoneGain;
    Ramp echoGain;
    Ramp roomFrames;
    Ramp echoFrames;
    // Первый кадр берёт громкости сразу: плавно идти не от чего.
    bool primed = false;
    // Сколько ещё секунд зона доигрывает после того, как её громкости ушли в 0.
    float zoneTail = 0.0f;

    ~State()
    {
        if (ready) {
            ma_node_uninit(&node.base, nullptr);
        }
        if (reflection) {
            iplReflectionEffectRelease(&reflection);
        }
        if (zoneReverb) {
            iplReflectionEffectRelease(&zoneReverb);
        }
        if (decode) {
            iplAmbisonicsDecodeEffectRelease(&decode);
        }
    }

    static float** channels(std::vector<std::vector<float>>& buffers, float** data)
    {
        for (int channel = 0; channel < kAmbisonicChannels; ++channel) {
            data[channel] = buffers[static_cast<std::size_t>(channel)].data();
        }

        return data;
    }

    // Посчитанный отзвук входа в амбисонику ambisonics; false - отклика нет.
    bool applyComputed(const float* input)
    {
        const std::uint32_t n = frameSize;
        computedGain.start(current.response.ir ? current.zone.computed : 0.0f, n);
        for (std::uint32_t i = 0; i < n; ++i) {
            computedInput[i] = input[i] * computedGain.next();
        }
        if (!current.response.ir) {
            return false;
        }
        float* inData = computedInput.data();
        IPLAudioBuffer in{1, static_cast<IPLint32>(n), &inData};
        float* fieldData[kAmbisonicChannels];
        IPLAudioBuffer field{kAmbisonicChannels, static_cast<IPLint32>(n), channels(ambisonics, fieldData)};
        IPLReflectionEffectParams params{};
        params.type = IPL_REFLECTIONEFFECTTYPE_HYBRID;
        params.ir = static_cast<IPLReflectionEffectIR>(current.response.ir);
        params.numChannels = std::min(current.response.channels, kAmbisonicChannels);
        params.irSize = current.response.irSize;
        std::copy(std::begin(current.response.reverbTimes), std::end(current.response.reverbTimes), params.reverbTimes);
        std::copy(std::begin(current.response.eq), std::end(current.response.eq), params.eq);
        params.delay = current.response.delay;
        iplReflectionEffectApply(reflection, &params, &in, &field, nullptr);

        return true;
    }

    // Хвост и эхо зон: хвост прибавляется к ambisonics (или пишется туда,
    // если там ещё пусто), эхо - в echo. false - зоны молчат.
    bool applyZone(const float* input, bool addToField)
    {
        const std::uint32_t n = frameSize;
        const ReverbPreset& zone = current.zone;
        const float frameSeconds = static_cast<float>(n) / sampleRate;
        if (zone.level > 0.0f || zone.echoLevel > 0.0f) {
            zoneTail = std::max(zone.decay, echoTail(zone));
        } else if (zoneTail <= 0.0f && zoneGain.value <= 0.0f && echoGain.value <= 0.0f) {
            return false;
        } else {
            zoneTail -= frameSeconds;
        }
        zoneGain.start(zone.level, n);
        echoGain.start(zone.echoLevel, n);
        roomFrames.start(roomDelaySeconds(zone.roomSize) * sampleRate, n);
        echoFrames.start(zone.echoDelay * sampleRate, n);
        for (std::uint32_t i = 0; i < n; ++i) {
            roomDelay.write(input[i]);
            zoneInput[i] = roomDelay.read(roomFrames.next()) * zoneGain.next();
            const float repeat = echoDelay.read(echoFrames.next());
            echoDelay.write(input[i] * echoGain.next() + repeat * zone.echoFeedback);
            echo[i] = repeat;
        }
        float* inData = zoneInput.data();
        IPLAudioBuffer in{1, static_cast<IPLint32>(n), &inData};
        float* fieldData[kAmbisonicChannels];
        auto& target = addToField ? zoneAmbisonics : ambisonics;
        IPLAudioBuffer field{kAmbisonicChannels, static_cast<IPLint32>(n), channels(target, fieldData)};
        IPLReflectionEffectParams params{};
        params.type = IPL_REFLECTIONEFFECTTYPE_PARAMETRIC;
        params.numChannels = kAmbisonicChannels;
        params.reverbTimes[kLowBand] = zone.decay;
        params.reverbTimes[kMidBand] = zone.decay;
        params.reverbTimes[kHighBand] = zone.decay * std::max(1.0f - zone.damping, kMinHighDecayShare);
        iplReflectionEffectApply(zoneReverb, &params, &in, &field, nullptr);
        if (addToField) {
            for (int channel = 0; channel < kAmbisonicChannels; ++channel) {
                const auto index = static_cast<std::size_t>(channel);
                for (std::uint32_t i = 0; i < n; ++i) {
                    ambisonics[index][i] += zoneAmbisonics[index][i];
                }
            }
        }

        return true;
    }

    void processFrame()
    {
        {
            std::unique_lock lock(paramsLock, std::try_to_lock);
            if (lock.owns_lock()) {
                current = pending;
            }
        }
        if (!primed) {
            const ReverbPreset& zone = current.zone;
            computedGain.value = current.response.ir ? zone.computed : 0.0f;
            zoneGain.value = zone.level;
            echoGain.value = zone.echoLevel;
            roomFrames.value = roomDelaySeconds(zone.roomSize) * sampleRate;
            echoFrames.value = zone.echoDelay * sampleRate;
            primed = true;
        }
        const std::uint32_t n = frameSize;
        float* out = queue.appendOutput();
        const float* input = queue.input(0);
        const bool computed = applyComputed(input);
        const bool zone = applyZone(input, computed);
        if (!computed && !zone) {
            std::fill(out, out + static_cast<std::size_t>(n) * kOutputChannels, 0.0f);
            queue.finishFrame();

            return;
        }
        float* fieldData[kAmbisonicChannels];
        IPLAudioBuffer field{kAmbisonicChannels, static_cast<IPLint32>(n), channels(ambisonics, fieldData)};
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
            const float repeat = zone ? echo[i] : 0.0f;
            out[i * kOutputChannels] = left[i] + repeat;
            out[i * kOutputChannels + 1] = right[i] + repeat;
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
    state.sampleRate = static_cast<float>(acoustics.sampleRate());
    state.hrtf = acoustics.hrtf();
    IPLAudioSettings audio{static_cast<IPLint32>(acoustics.sampleRate()), static_cast<IPLint32>(state.frameSize)};
    IPLReflectionEffectSettings reflection{};
    reflection.type = IPL_REFLECTIONEFFECTTYPE_HYBRID;
    reflection.irSize = static_cast<IPLint32>(kReverbDuration * static_cast<float>(acoustics.sampleRate()));
    reflection.numChannels = kAmbisonicChannels;
    IPLReflectionEffectSettings zone = reflection;
    zone.type = IPL_REFLECTIONEFFECTTYPE_PARAMETRIC;
    IPLAmbisonicsDecodeEffectSettings decode{};
    decode.speakerLayout.type = IPL_SPEAKERLAYOUTTYPE_STEREO;
    decode.hrtf = state.hrtf;
    decode.maxOrder = kOrder;
    if (iplReflectionEffectCreate(acoustics.context(), &audio, &reflection, &state.reflection) != IPL_STATUS_SUCCESS
        || iplReflectionEffectCreate(acoustics.context(), &audio, &zone, &state.zoneReverb) != IPL_STATUS_SUCCESS
        || iplAmbisonicsDecodeEffectCreate(acoustics.context(), &audio, &decode, &state.decode) != IPL_STATUS_SUCCESS) {
        return;
    }
    state.queue = AudioFrameQueue(kInputChannels, kOutputChannels, state.frameSize);
    state.ambisonics.assign(kAmbisonicChannels, std::vector<float>(state.frameSize));
    state.zoneAmbisonics.assign(kAmbisonicChannels, std::vector<float>(state.frameSize));
    state.computedInput.resize(state.frameSize);
    state.zoneInput.resize(state.frameSize);
    state.echo.resize(state.frameSize);
    state.roomDelay = AudioDelayLine(
        static_cast<std::size_t>(std::ceil(roomDelaySeconds(kMaxZoneRoomSize) * state.sampleRate))
    );
    state.echoDelay = AudioDelayLine(static_cast<std::size_t>(std::ceil(kMaxZoneEchoDelay * state.sampleRate)));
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
