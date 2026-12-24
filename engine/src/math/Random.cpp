#include "yqlora/math/Random.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Постоянные PCG32 из статьи O'Neill: множитель линейного конгруэнтного
// генератора 64 бит и нечётное приращение потока по умолчанию.
constexpr std::uint64_t kMultiplier = 6364136223846793005ULL;
constexpr std::uint64_t kIncrement = 1442695040888963407ULL;
// Поворот XSH RR: 64-битное состояние даёт 32 бита.
constexpr int kXorShift = 18;
constexpr int kOutputShift = 27;
constexpr int kRotationShift = 59;
constexpr std::uint32_t kRotationMask = 31;

// float имеет 24 значащих бита: старшие 24 бита числа делят на 2^24, и
// получается равномерное [0, 1) без округления к 1.
constexpr int kFloatBitsShift = 8;
constexpr float kFloatUnit = 1.0f / 16777216.0f;

// Хеш PCG (Jarzynski, Olano, "Hash Functions for GPU Rendering", 2020).
constexpr std::uint32_t kHashMultiplier = 747796405u;
constexpr std::uint32_t kHashIncrement = 2891336453u;
constexpr std::uint32_t kHashWordMultiplier = 277803737u;
constexpr int kHashSelectShift = 28;
constexpr std::uint32_t kHashSelectBase = 4u;
constexpr int kHashFinalShift = 22;
// Золотое сечение 2^32: разводит соседние salt далеко друг от друга.
constexpr std::uint32_t kGoldenRatio32 = 0x9E3779B9u;

std::uint32_t rotateRight(std::uint32_t value, std::uint32_t shift)
{
    return (value >> shift) | (value << ((0u - shift) & kRotationMask));
}

std::uint32_t pcgHash(std::uint32_t input)
{
    const std::uint32_t state = input * kHashMultiplier + kHashIncrement;
    const std::uint32_t word = ((state >> ((state >> kHashSelectShift) + kHashSelectBase)) ^ state)
                               * kHashWordMultiplier;

    return (word >> kHashFinalShift) ^ word;
}

float unitFromBits(std::uint32_t bits)
{
    return static_cast<float>(bits >> kFloatBitsShift) * kFloatUnit;
}

} // namespace

Random::Random(std::uint64_t seed)
{
    next();
    m_state += seed;
    next();
}

std::uint32_t Random::next()
{
    const std::uint64_t old = m_state;
    m_state = old * kMultiplier + kIncrement;
    const auto shifted = static_cast<std::uint32_t>(((old >> kXorShift) ^ old) >> kOutputShift);

    return rotateRight(shifted, static_cast<std::uint32_t>(old >> kRotationShift));
}

float Random::unit()
{
    return unitFromBits(next());
}

float Random::range(float min, float max)
{
    return min + (max - min) * unit();
}

Vec3 Random::onUnitSphere()
{
    // Равномерно по высоте и по углу вокруг оси - равномерно по сфере
    // (теорема Архимеда о площади пояса).
    const float z = range(-1.0f, 1.0f);
    const float angle = glm::two_pi<float>() * unit();
    const float ring = std::sqrt(std::max(0.0f, 1.0f - z * z));

    return {ring * std::cos(angle), ring * std::sin(angle), z};
}

Vec2 Random::insideUnitCircle()
{
    // Корень из доли радиуса: площадь кольца растёт с радиусом.
    const float radius = std::sqrt(unit());
    const float angle = glm::two_pi<float>() * unit();

    return {radius * std::cos(angle), radius * std::sin(angle)};
}

float hashUnit(std::uint32_t seed, std::uint32_t salt)
{
    return unitFromBits(pcgHash(seed ^ pcgHash(salt * kGoldenRatio32)));
}

} // namespace yqlora
