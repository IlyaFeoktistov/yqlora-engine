#pragma once

#include <cstdint>
#include <string_view>

namespace yqlora {

// 64-битный хэш строки (FNV-1a), одинаковый на любой машине и в любой сборке,
// в отличие от std::hash: из него выводятся ID, которые должны совпадать между
// запусками (узлы модели по их ключам).
constexpr std::uint64_t stableHash(std::string_view text)
{
    constexpr std::uint64_t kOffsetBasis = 0xCBF29CE484222325ULL;
    constexpr std::uint64_t kPrime = 0x100000001B3ULL;
    std::uint64_t hash = kOffsetBasis;
    for (const char c : text) {
        hash ^= static_cast<std::uint8_t>(c);
        hash *= kPrime;
    }

    return hash;
}

// Ключ seed, перемешанный с числом value (splitmix64: Steele, Lea, Flood,
// 2014): ключ меняется от любого из чисел и от их порядка. Так собирается
// ключ содержимого из ревизий и размеров.
constexpr std::uint64_t mixHash(std::uint64_t seed, std::uint64_t value)
{
    constexpr std::uint64_t kIncrement = 0x9E3779B97F4A7C15ULL;
    constexpr std::uint64_t kFirst = 0xBF58476D1CE4E5B9ULL;
    constexpr std::uint64_t kSecond = 0x94D049BB133111EBULL;
    constexpr unsigned kShifts[] = {30U, 27U, 31U};
    std::uint64_t z = seed + value + kIncrement;
    z = (z ^ (z >> kShifts[0])) * kFirst;
    z = (z ^ (z >> kShifts[1])) * kSecond;

    return z ^ (z >> kShifts[2]);
}

} // namespace yqlora
