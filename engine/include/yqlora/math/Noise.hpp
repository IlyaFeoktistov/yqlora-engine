#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>
#include <memory>

namespace yqlora {

enum class NoiseKind : std::uint8_t {
    OpenSimplex2,
    // Плавнее OpenSimplex2, чуть медленнее.
    OpenSimplex2S,
    // Ячейки вокруг случайных точек: камни, чешуя, трещины.
    Cellular,
    Perlin,
    ValueCubic,
    // Случайные значения в узлах сетки, между ними - линейно.
    Value,
};

// Как октавы складываются в фрактал.
enum class NoiseFractal : std::uint8_t {
    None,
    // Сумма октав: облака, холмы.
    FBm,
    // Острые гребни: горные хребты.
    Ridged,
    // Значение отражается туда и обратно: полосы, слои.
    PingPong,
};

enum class CellularDistance : std::uint8_t {
    Euclidean,
    EuclideanSq,
    Manhattan,
    Hybrid,
};

// Что ячеистый шум отдаёт в точке: значение её ячейки или расстояния до
// ближайшей точки (Distance) и второй ближайшей (Distance2) и их сочетания.
enum class CellularReturn : std::uint8_t {
    CellValue,
    Distance,
    Distance2,
    Distance2Add,
    Distance2Sub,
    Distance2Mul,
    Distance2Div,
};

// Чем сдвигаются точки перед шумом.
enum class NoiseWarp : std::uint8_t {
    None,
    OpenSimplex2,
    // Как OpenSimplex2, грубее и быстрее.
    OpenSimplex2Reduced,
    BasicGrid,
};

enum class NoiseWarpFractal : std::uint8_t {
    None,
    // Каждая октава искажает точку, уже сдвинутую прошлыми.
    Progressive,
    // Каждая октава искажает исходную точку.
    Independent,
};

inline constexpr float kDefaultNoiseFrequency = 0.01f;
inline constexpr int kDefaultNoiseOctaves = 3;
inline constexpr int kMaxNoiseOctaves = 16;
inline constexpr float kDefaultNoiseLacunarity = 2.0f;
inline constexpr float kDefaultNoiseGain = 0.5f;
inline constexpr float kDefaultPingPongStrength = 2.0f;
inline constexpr float kDefaultWarpAmplitude = 30.0f;
inline constexpr float kDefaultWarpFrequency = 0.05f;

// Настройки шума: одна запись для кода, скриптов, ресурса шума и текстуры
// шума. Частоты - колебаний на единицу пространства, смещения и амплитуды -
// в единицах пространства.
struct NoiseSettings {
    NoiseKind kind = NoiseKind::OpenSimplex2;
    int seed = 0;
    float frequency = kDefaultNoiseFrequency;
    // Сдвигает шум в пространстве, не меняя его вида.
    Vec3 offset{0.0f};

    NoiseFractal fractal = NoiseFractal::None;
    int octaves = kDefaultNoiseOctaves;
    // Во сколько раз частота каждой следующей октавы больше.
    float lacunarity = kDefaultNoiseLacunarity;
    // Во сколько раз сила каждой следующей октавы меньше.
    float gain = kDefaultNoiseGain;
    // 0..1: насколько октава слабеет там, где прошлые дали малое значение.
    float weightedStrength = 0.0f;
    float pingPongStrength = kDefaultPingPongStrength;

    CellularDistance cellularDistance = CellularDistance::EuclideanSq;
    CellularReturn cellularReturn = CellularReturn::Distance;
    // 0..1: насколько точки ячеек отходят от узлов сетки.
    float cellularJitter = 1.0f;

    NoiseWarp warp = NoiseWarp::None;
    float warpAmplitude = kDefaultWarpAmplitude;
    float warpFrequency = kDefaultWarpFrequency;
    NoiseWarpFractal warpFractal = NoiseWarpFractal::None;
    int warpOctaves = kDefaultNoiseOctaves;
    float warpLacunarity = kDefaultNoiseLacunarity;
    float warpGain = kDefaultNoiseGain;

    bool operator==(const NoiseSettings&) const = default;
};

// Шум по настройкам: значения в [-1, 1] в точках 2D и 3D. Копия дешёвая,
// sample и warp константны и вызываются из нескольких потоков сразу.
class YQLORA_API Noise {
public:
    explicit Noise(const NoiseSettings& settings = {});

    const NoiseSettings& settings() const
    {
        return m_settings;
    }

    // Все настройки разом: объекта с наполовину применёнными нет.
    void setSettings(const NoiseSettings& settings);

    // 2D берёт из offset x и y.
    float sample(float x, float y) const;
    float sample(const Vec2& point) const;
    float sample(const Vec3& point) const;

    // Точка, сдвинутая искажением области (без warp - она же); sample
    // берёт шум в такой точке.
    Vec2 warp(const Vec2& point) const;
    Vec3 warp(const Vec3& point) const;

private:
    struct Generators;

    NoiseSettings m_settings;
    // Общие у копий: настройки меняются только заменой целиком.
    std::shared_ptr<const Generators> m_generators;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::NoiseKind, "OpenSimplex2", "OpenSimplex2S", "Cellular", "Perlin", "ValueCubic", "Value")
YQLORA_ENUM_NAMES(yqlora::NoiseFractal, "None", "FBm", "Ridged", "PingPong")
YQLORA_ENUM_NAMES(yqlora::CellularDistance, "Euclidean", "EuclideanSq", "Manhattan", "Hybrid")
YQLORA_ENUM_NAMES(
    yqlora::CellularReturn,
    "CellValue",
    "Distance",
    "Distance2",
    "Distance2Add",
    "Distance2Sub",
    "Distance2Mul",
    "Distance2Div"
)
YQLORA_ENUM_NAMES(yqlora::NoiseWarp, "None", "OpenSimplex2", "OpenSimplex2Reduced", "BasicGrid")
YQLORA_ENUM_NAMES(yqlora::NoiseWarpFractal, "None", "Progressive", "Independent")

YQLORA_RECORD(
    yqlora::NoiseSettings,
    field("kind", &yqlora::NoiseSettings::kind),
    field("seed", &yqlora::NoiseSettings::seed),
    field("frequency", &yqlora::NoiseSettings::frequency).min(0.0f),
    field("offset", &yqlora::NoiseSettings::offset),
    field("fractal", &yqlora::NoiseSettings::fractal),
    field("octaves", &yqlora::NoiseSettings::octaves)
        .range(1.0f, static_cast<float>(yqlora::kMaxNoiseOctaves))
        .shownWhen("fractal", {"FBm", "Ridged", "PingPong"}),
    field("lacunarity", &yqlora::NoiseSettings::lacunarity)
        .min(0.0f)
        .shownWhen("fractal", {"FBm", "Ridged", "PingPong"}),
    field("gain", &yqlora::NoiseSettings::gain).min(0.0f).shownWhen("fractal", {"FBm", "Ridged", "PingPong"}),
    field("weightedStrength", &yqlora::NoiseSettings::weightedStrength)
        .range(0.0f, 1.0f)
        .shownWhen("fractal", {"FBm", "Ridged", "PingPong"}),
    field("pingPongStrength", &yqlora::NoiseSettings::pingPongStrength).min(0.0f).shownWhen("fractal", {"PingPong"}),
    field("cellularDistance", &yqlora::NoiseSettings::cellularDistance).shownWhen("kind", {"Cellular"}),
    field("cellularReturn", &yqlora::NoiseSettings::cellularReturn).shownWhen("kind", {"Cellular"}),
    field("cellularJitter", &yqlora::NoiseSettings::cellularJitter).range(0.0f, 1.0f).shownWhen("kind", {"Cellular"}),
    field("warp", &yqlora::NoiseSettings::warp),
    field("warpAmplitude", &yqlora::NoiseSettings::warpAmplitude)
        .shownWhen("warp", {"OpenSimplex2", "OpenSimplex2Reduced", "BasicGrid"}),
    field("warpFrequency", &yqlora::NoiseSettings::warpFrequency)
        .min(0.0f)
        .shownWhen("warp", {"OpenSimplex2", "OpenSimplex2Reduced", "BasicGrid"}),
    field("warpFractal", &yqlora::NoiseSettings::warpFractal)
        .shownWhen("warp", {"OpenSimplex2", "OpenSimplex2Reduced", "BasicGrid"}),
    field("warpOctaves", &yqlora::NoiseSettings::warpOctaves)
        .range(1.0f, static_cast<float>(yqlora::kMaxNoiseOctaves))
        .shownWhen("warpFractal", {"Progressive", "Independent"}),
    field("warpLacunarity", &yqlora::NoiseSettings::warpLacunarity)
        .min(0.0f)
        .shownWhen("warpFractal", {"Progressive", "Independent"}),
    field("warpGain", &yqlora::NoiseSettings::warpGain)
        .min(0.0f)
        .shownWhen("warpFractal", {"Progressive", "Independent"})
)
