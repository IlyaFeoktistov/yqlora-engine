#include "yqlora/math/Noise.hpp"

#include <FastNoiseLite.h>

#include <algorithm>

namespace yqlora {

namespace {

FastNoiseLite::NoiseType toLibrary(NoiseKind kind)
{
    switch (kind) {
    case NoiseKind::OpenSimplex2: return FastNoiseLite::NoiseType_OpenSimplex2;
    case NoiseKind::OpenSimplex2S: return FastNoiseLite::NoiseType_OpenSimplex2S;
    case NoiseKind::Cellular: return FastNoiseLite::NoiseType_Cellular;
    case NoiseKind::Perlin: return FastNoiseLite::NoiseType_Perlin;
    case NoiseKind::ValueCubic: return FastNoiseLite::NoiseType_ValueCubic;
    case NoiseKind::Value: return FastNoiseLite::NoiseType_Value;
    }

    return FastNoiseLite::NoiseType_OpenSimplex2;
}

FastNoiseLite::FractalType toLibrary(NoiseFractal fractal)
{
    switch (fractal) {
    case NoiseFractal::None: return FastNoiseLite::FractalType_None;
    case NoiseFractal::FBm: return FastNoiseLite::FractalType_FBm;
    case NoiseFractal::Ridged: return FastNoiseLite::FractalType_Ridged;
    case NoiseFractal::PingPong: return FastNoiseLite::FractalType_PingPong;
    }

    return FastNoiseLite::FractalType_None;
}

FastNoiseLite::FractalType toLibrary(NoiseWarpFractal fractal)
{
    switch (fractal) {
    case NoiseWarpFractal::None: return FastNoiseLite::FractalType_None;
    case NoiseWarpFractal::Progressive: return FastNoiseLite::FractalType_DomainWarpProgressive;
    case NoiseWarpFractal::Independent: return FastNoiseLite::FractalType_DomainWarpIndependent;
    }

    return FastNoiseLite::FractalType_None;
}

FastNoiseLite::CellularDistanceFunction toLibrary(CellularDistance distance)
{
    switch (distance) {
    case CellularDistance::Euclidean: return FastNoiseLite::CellularDistanceFunction_Euclidean;
    case CellularDistance::EuclideanSq: return FastNoiseLite::CellularDistanceFunction_EuclideanSq;
    case CellularDistance::Manhattan: return FastNoiseLite::CellularDistanceFunction_Manhattan;
    case CellularDistance::Hybrid: return FastNoiseLite::CellularDistanceFunction_Hybrid;
    }

    return FastNoiseLite::CellularDistanceFunction_EuclideanSq;
}

FastNoiseLite::CellularReturnType toLibrary(CellularReturn value)
{
    switch (value) {
    case CellularReturn::CellValue: return FastNoiseLite::CellularReturnType_CellValue;
    case CellularReturn::Distance: return FastNoiseLite::CellularReturnType_Distance;
    case CellularReturn::Distance2: return FastNoiseLite::CellularReturnType_Distance2;
    case CellularReturn::Distance2Add: return FastNoiseLite::CellularReturnType_Distance2Add;
    case CellularReturn::Distance2Sub: return FastNoiseLite::CellularReturnType_Distance2Sub;
    case CellularReturn::Distance2Mul: return FastNoiseLite::CellularReturnType_Distance2Mul;
    case CellularReturn::Distance2Div: return FastNoiseLite::CellularReturnType_Distance2Div;
    }

    return FastNoiseLite::CellularReturnType_Distance;
}

FastNoiseLite::DomainWarpType toLibrary(NoiseWarp warp)
{
    switch (warp) {
    case NoiseWarp::None:
    case NoiseWarp::OpenSimplex2: return FastNoiseLite::DomainWarpType_OpenSimplex2;
    case NoiseWarp::OpenSimplex2Reduced: return FastNoiseLite::DomainWarpType_OpenSimplex2Reduced;
    case NoiseWarp::BasicGrid: return FastNoiseLite::DomainWarpType_BasicGrid;
    }

    return FastNoiseLite::DomainWarpType_OpenSimplex2;
}

// Библиотека считает октавы циклом, поэтому огромное число из файла
// подвесило бы каждое значение.
int clampOctaves(int octaves)
{
    return std::clamp(octaves, 1, kMaxNoiseOctaves);
}

// Фракталы Ridged и PingPong выходят за 1 на ошибку округления float.
float clampUnit(float value)
{
    return std::clamp(value, -1.0f, 1.0f);
}

} // namespace

// В библиотеке один тип фрактала на объект, а у шума и у искажения они свои,
// поэтому объектов два.
struct Noise::Generators {
    FastNoiseLite noise;
    FastNoiseLite warp;
    bool warped = false;
};

Noise::Noise(const NoiseSettings& settings)
{
    setSettings(settings);
}

void Noise::setSettings(const NoiseSettings& settings)
{
    auto generators = std::make_shared<Generators>();

    FastNoiseLite& noise = generators->noise;
    noise.SetSeed(settings.seed);
    noise.SetFrequency(settings.frequency);
    noise.SetNoiseType(toLibrary(settings.kind));
    noise.SetFractalType(toLibrary(settings.fractal));
    noise.SetFractalOctaves(clampOctaves(settings.octaves));
    noise.SetFractalLacunarity(settings.lacunarity);
    noise.SetFractalGain(settings.gain);
    noise.SetFractalWeightedStrength(settings.weightedStrength);
    noise.SetFractalPingPongStrength(settings.pingPongStrength);
    noise.SetCellularDistanceFunction(toLibrary(settings.cellularDistance));
    noise.SetCellularReturnType(toLibrary(settings.cellularReturn));
    noise.SetCellularJitter(settings.cellularJitter);

    FastNoiseLite& warp = generators->warp;
    warp.SetSeed(settings.seed);
    warp.SetFrequency(settings.warpFrequency);
    warp.SetDomainWarpType(toLibrary(settings.warp));
    warp.SetDomainWarpAmp(settings.warpAmplitude);
    warp.SetFractalType(toLibrary(settings.warpFractal));
    warp.SetFractalOctaves(clampOctaves(settings.warpOctaves));
    warp.SetFractalLacunarity(settings.warpLacunarity);
    warp.SetFractalGain(settings.warpGain);
    generators->warped = settings.warp != NoiseWarp::None;

    m_settings = settings;
    m_generators = std::move(generators);
}

float Noise::sample(float x, float y) const
{
    return sample(Vec2(x, y));
}

float Noise::sample(const Vec2& point) const
{
    const Vec2 shifted = warp(point) + Vec2(m_settings.offset);

    return clampUnit(m_generators->noise.GetNoise(shifted.x, shifted.y));
}

float Noise::sample(const Vec3& point) const
{
    const Vec3 shifted = warp(point) + m_settings.offset;

    return clampUnit(m_generators->noise.GetNoise(shifted.x, shifted.y, shifted.z));
}

// Искажение берётся там же, где шум (со сдвигом offset), а возвращается
// точка без сдвига: sample добавляет его сам.
Vec2 Noise::warp(const Vec2& point) const
{
    if (!m_generators->warped) {
        return point;
    }

    const Vec2 offset(m_settings.offset);
    Vec2 shifted = point + offset;
    m_generators->warp.DomainWarp(shifted.x, shifted.y);

    return shifted - offset;
}

Vec3 Noise::warp(const Vec3& point) const
{
    if (!m_generators->warped) {
        return point;
    }

    Vec3 shifted = point + m_settings.offset;
    m_generators->warp.DomainWarp(shifted.x, shifted.y, shifted.z);

    return shifted - m_settings.offset;
}

} // namespace yqlora
