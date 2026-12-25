#include "yqlora/audio/Acoustics.hpp"

#include "yqlora/core/Log.hpp"

#include <phonon.h>

namespace yqlora {

namespace {

// Длина кадра Steam Audio в отсчётах: 256 при 48 кГц - около 5 мс задержки,
// а обработка ещё не дробится на слишком мелкие куски.
constexpr int kFrameSize = 256;

void IPLCALL logSteamAudio(IPLLogLevel level, const char* message)
{
    if (level == IPL_LOGLEVEL_ERROR) {
        log::error("Steam Audio: {}", message);
    } else if (level == IPL_LOGLEVEL_WARNING) {
        log::warn("Steam Audio: {}", message);
    }
}

} // namespace

Acoustics::Acoustics(std::uint32_t sampleRate)
    : m_sampleRate(sampleRate)
{
    IPLContextSettings settings{};
    settings.version = STEAMAUDIO_VERSION;
    settings.logCallback = logSteamAudio;
    // AVX-512 на части процессоров сбрасывает частоту, и звук считается
    // медленнее: документация Steam Audio советует потолок AVX2.
    settings.simdLevel = IPL_SIMDLEVEL_AVX2;
    if (iplContextCreate(&settings, &m_context) != IPL_STATUS_SUCCESS) {
        log::warn("Steam Audio did not start: sound is panned, without HRTF and air absorption");
        m_context = nullptr;

        return;
    }
    IPLAudioSettings audio{static_cast<IPLint32>(sampleRate), kFrameSize};
    IPLHRTFSettings hrtf{};
    hrtf.type = IPL_HRTFTYPE_DEFAULT;
    hrtf.volume = 1.0f;
    hrtf.normType = IPL_HRTFNORMTYPE_NONE;
    if (iplHRTFCreate(m_context, &audio, &hrtf, &m_hrtf) != IPL_STATUS_SUCCESS) {
        log::warn("Steam Audio HRTF is not created: sound is panned");
        m_hrtf = nullptr;
    }
    // Embree точнее встроенного трассировщика на стыках коробок уровня
    // (луч вдоль общей грани двух коробок у него проскальзывает) и быстрее.
    IPLEmbreeDeviceSettings embree{};
    if (iplEmbreeDeviceCreate(m_context, &embree, &m_embree) != IPL_STATUS_SUCCESS) {
        log::warn("Steam Audio: Embree did not start, its own ray tracer is used");
        m_embree = nullptr;
    }
}

Acoustics::~Acoustics()
{
    if (m_embree) {
        iplEmbreeDeviceRelease(&m_embree);
    }
    if (m_hrtf) {
        iplHRTFRelease(&m_hrtf);
    }
    if (m_context) {
        iplContextRelease(&m_context);
    }
}

int Acoustics::frameSize() const
{
    return kFrameSize;
}

AcousticBands Acoustics::airAbsorption(float distance) const
{
    AcousticBands bands{1.0f, 1.0f, 1.0f};
    if (!m_context) {
        return bands;
    }
    IPLAirAbsorptionModel model{};
    model.type = IPL_AIRABSORPTIONTYPE_DEFAULT;
    const IPLVector3 source{0.0f, 0.0f, -distance};
    const IPLVector3 listener{0.0f, 0.0f, 0.0f};
    iplAirAbsorptionCalculate(m_context, source, listener, &model, bands.data());

    return bands;
}

} // namespace yqlora
