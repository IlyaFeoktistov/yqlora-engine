#pragma once

#include "yqlora/core/Export.hpp"

#include <array>
#include <cstdint>

// Ручки Steam Audio (DECLARE_OPAQUE_HANDLE в phonon.h).
struct _IPLContext_t;
struct _IPLHRTF_t;
struct _IPLEmbreeDevice_t;

namespace yqlora {

// Полосы частот Steam Audio: низкие, средние, высокие.
inline constexpr std::size_t kAcousticBands = 3;
using AcousticBands = std::array<float, kAcousticBands>;

// Steam Audio программы: контекст и HRTF по умолчанию (усреднённые уши,
// встроенные в библиотеку). Один на звуковой движок; не создался - звук
// идёт без него, панорамой. Steam Audio обрабатывает звук кадрами
// постоянной длины frameSize.
class YQLORA_API Acoustics {
public:
    explicit Acoustics(std::uint32_t sampleRate);
    ~Acoustics();

    Acoustics(const Acoustics&) = delete;
    Acoustics& operator=(const Acoustics&) = delete;

    bool ready() const
    {
        return m_hrtf != nullptr;
    }

    _IPLContext_t* context() const
    {
        return m_context;
    }

    _IPLHRTF_t* hrtf() const
    {
        return m_hrtf;
    }

    // Трассировщик лучей сцен (Embree); nullptr - встроенный Steam Audio.
    _IPLEmbreeDevice_t* embree() const
    {
        return m_embree;
    }

    std::uint32_t sampleRate() const
    {
        return m_sampleRate;
    }

    int frameSize() const;

    // Сколько от каждой полосы оставляет воздух на расстоянии distance, 0..1.
    AcousticBands airAbsorption(float distance) const;

private:
    std::uint32_t m_sampleRate = 0;
    _IPLContext_t* m_context = nullptr;
    _IPLHRTF_t* m_hrtf = nullptr;
    _IPLEmbreeDevice_t* m_embree = nullptr;
};

} // namespace yqlora
