#include "yqlora/math/Random.hpp"
#include "yqlora/particles/ParticleBuffer.hpp"
#include "yqlora/particles/ParticleSteps.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>

namespace yqlora {

namespace {

// Случайное число тратится только там, где значение случайное: так
// добавленный модуль с постоянными значениями не сдвигает случайные
// значения других модулей.
float randomFor(ParticleValueMode mode, Random& random)
{
    return mode == ParticleValueMode::Range ? random.unit() : 0.0f;
}

float randomFor(ParticleColorMode mode, Random& random)
{
    return mode == ParticleColorMode::Range ? random.unit() : 0.0f;
}

float sample(const ParticleFloat& value, float time, Random& random)
{
    return evaluate(value, time, randomFor(value.mode, random));
}

} // namespace

void spawnParticles(const StartModule& module, ParticleSpawn& step)
{
    ParticleBuffer& particles = step.particles;
    Random& random = step.random;
    for (std::size_t i = step.first; i < particles.size(); ++i) {
        const std::size_t spawned = i - step.first;
        const float time = step.effectTimes[spawned];
        particles.lifetimes[i] = std::max(0.0f, sample(module.lifetime, time, random));
        step.speeds[spawned] = sample(module.speed, time, random);
        const float size = std::max(0.0f, sample(module.size, time, random));
        particles.startSizes[i] = size;
        particles.sizes[i] = size;
        particles.rotations[i] = glm::radians(sample(module.rotation, time, random));
        const Vec4 color = evaluate(module.color, time, randomFor(module.color.mode, random));
        particles.startColors[i] = color;
        particles.colors[i] = color;
    }
}

} // namespace yqlora
