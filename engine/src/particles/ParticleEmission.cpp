#include "yqlora/math/Random.hpp"
#include "yqlora/particles/ParticleSteps.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace yqlora {

namespace {

// Целая часть накопленных частиц уходит в рождение, дробная остаётся до
// следующего шага.
std::int64_t takeWhole(float& carry)
{
    const float whole = std::floor(carry);
    carry -= whole;

    return static_cast<std::int64_t>(whole);
}

// Сколько повторов вспышки попадает в [from, to).
std::int64_t burstRepeatsIn(const ParticleBurst& burst, float from, float to)
{
    const std::int64_t cycles = std::max(burst.cycles, 1);
    if (burst.interval <= 0.0f) {
        return burst.time >= from && burst.time < to ? cycles : 0;
    }
    // Повтор c - в time + c * interval; первый не раньше from, последний раньше to.
    const auto first = static_cast<std::int64_t>(std::ceil((from - burst.time) / burst.interval));
    const auto end = static_cast<std::int64_t>(std::ceil((to - burst.time) / burst.interval));

    return std::max<std::int64_t>(0, std::min(end, cycles) - std::max<std::int64_t>(first, 0));
}

} // namespace

int emitParticles(const EmissionModule& module, ParticleEmit& step)
{
    const float span = step.to - step.from;
    const float random = module.rate.mode == ParticleValueMode::Range ? step.random.unit() : 0.0f;
    const float rate = std::max(0.0f, evaluate(module.rate, step.from / step.duration, random));
    step.carry.time += rate * span;
    step.carry.distance += std::max(0.0f, module.ratePerMeter) * step.distance;
    std::int64_t count = takeWhole(step.carry.time) + takeWhole(step.carry.distance);
    for (const ParticleBurst& burst : module.bursts) {
        count += burstRepeatsIn(burst, step.from, step.to) * std::max(burst.count, 0);
    }

    return static_cast<int>(std::min<std::int64_t>(count, std::numeric_limits<int>::max()));
}

} // namespace yqlora
