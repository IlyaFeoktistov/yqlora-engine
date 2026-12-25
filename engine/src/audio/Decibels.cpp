#include "yqlora/audio/Decibels.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Децибелы амплитуды: 20 на каждый порядок.
constexpr float kDecibelsPerDecade = 20.0f;
constexpr float kDecade = 10.0f;

} // namespace

float volumeToDecibels(float volume)
{
    if (volume <= 0.0f) {
        return kMinDecibels;
    }

    return std::max(kDecibelsPerDecade * std::log10(volume), kMinDecibels);
}

float decibelsToVolume(float decibels)
{
    if (decibels <= kMinDecibels) {
        return 0.0f;
    }

    return std::pow(kDecade, decibels / kDecibelsPerDecade);
}

} // namespace yqlora
