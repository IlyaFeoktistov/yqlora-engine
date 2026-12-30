#include "yqlora/math/Random.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/particles/ParticleBuffer.hpp"
#include "yqlora/particles/ParticleSteps.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace yqlora {

namespace {

// Своё случайное число частицы для силы: не совпадает с солями модулей за
// время жизни ("Nois").
constexpr std::uint32_t kStrengthSalt = 0x4e6f6973;

// Сдвиги точек шума осей Y и Z от точки оси X: так далеко, что значения
// осей не связаны, и в разные стороны, чтобы они не шли по одной прямой.
constexpr std::array kAxisOffsets{
    Vec3(0.0f),
    Vec3(1013.7f, -517.3f, 241.9f),
    Vec3(-733.1f, 389.5f, 1307.3f),
};

std::optional<Noise> noiseOf(const NoiseModule& module, ResourceCache* resources)
{
    if (module.noise.id == 0) {
        return Noise(module.settings);
    }
    const NoiseData* shared = resources ? resources->find<NoiseData>(module.noise.id) : nullptr;

    return shared ? std::optional(Noise(shared->settings)) : std::nullopt;
}

} // namespace

void updateParticles(const NoiseModule& module, ParticleUpdate& step)
{
    const std::optional<Noise> noise = noiseOf(module, step.resources);
    if (!noise) {
        return;
    }
    const ParticleBuffer& particles = step.particles;
    const Vec3 flow = module.scroll * step.time;
    for (std::size_t i = 0; i < particles.size(); ++i) {
        const float random = module.strength.mode == ParticleValueMode::Range
                                 ? hashUnit(particles.seeds[i], kStrengthSalt)
                                 : 0.0f;
        const float strength = evaluate(module.strength, particles.lifeFraction(i), random);
        const Vec3 point = particles.positions[i] - flow;
        Vec3 turbulence{0.0f};
        for (std::size_t axis = 0; axis < kAxisOffsets.size(); ++axis) {
            turbulence[static_cast<int>(axis)] = noise->sample(point + kAxisOffsets[axis]);
        }
        step.extraVelocities[i] += turbulence * strength;
    }
}

} // namespace yqlora
