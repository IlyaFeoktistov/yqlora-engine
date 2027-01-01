#include "yqlora/math/Random.hpp"
#include "yqlora/particles/ParticleBuffer.hpp"
#include "yqlora/particles/ParticleSteps.hpp"

#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace yqlora {

namespace {

// Своё случайное число частицы у каждого значения: у скорости по X и по Y
// оно разное, иначе диапазоны осей менялись бы вместе.
enum class Salt : std::uint32_t {
    VelocityX = 1,
    VelocityY,
    VelocityZ,
    Spin,
    Frame,
};

float lifetimeValue(const ParticleFloat& value, const ParticleBuffer& particles, std::size_t index, Salt salt)
{
    const float random = value.mode == ParticleValueMode::Range
                             ? hashUnit(particles.seeds[index], static_cast<std::uint32_t>(salt))
                             : 0.0f;

    return evaluate(value, particles.lifeFraction(index), random);
}

} // namespace

void updateParticles(const GravityModule& module, ParticleUpdate& step)
{
    const Vec3 change = step.gravity * module.scale * step.deltaSeconds;
    for (Vec3& velocity : step.particles.velocities) {
        velocity += change;
    }
}

void updateParticles(const DragModule& module, ParticleUpdate& step)
{
    const float keep = std::exp(-std::max(module.drag, 0.0f) * step.deltaSeconds);
    for (Vec3& velocity : step.particles.velocities) {
        velocity *= keep;
    }
}

void updateParticles(const WindModule& module, ParticleUpdate& step)
{
    if (!step.wind || module.influence <= 0.0f) {
        return;
    }
    const Mat3 axes(step.toWorld);
    if (glm::determinant(axes) == 0.0f) {
        return;
    }
    // Ветер - в мире, скорости частиц - в осях эффекта.
    const Mat3 toEffect = glm::inverse(axes);
    // Доля отставания от ветра, что остаётся за шаг: от длины кадра не зависит.
    const float keep = std::exp(-module.influence * step.deltaSeconds);
    ParticleBuffer& particles = step.particles;
    for (std::size_t i = 0; i < particles.size(); ++i) {
        const Vec3 world = Vec3(step.toWorld * Vec4(particles.positions[i], 1.0f));
        const Vec3 wind = toEffect * (*step.wind)(world);
        particles.velocities[i] = wind + (particles.velocities[i] - wind) * keep;
    }
}

void updateParticles(const VelocityOverLifetimeModule& module, ParticleUpdate& step)
{
    const ParticleBuffer& particles = step.particles;
    for (std::size_t i = 0; i < particles.size(); ++i) {
        step.extraVelocities[i] += Vec3{
            lifetimeValue(module.x, particles, i, Salt::VelocityX),
            lifetimeValue(module.y, particles, i, Salt::VelocityY),
            lifetimeValue(module.z, particles, i, Salt::VelocityZ),
        };
    }
}

void updateParticles(const ColorOverLifetimeModule& module, ParticleUpdate& step)
{
    ParticleBuffer& particles = step.particles;
    for (std::size_t i = 0; i < particles.size(); ++i) {
        particles.colors[i] = particles.startColors[i] * evaluate(module.gradient, particles.lifeFraction(i));
    }
}

void updateParticles(const SizeOverLifetimeModule& module, ParticleUpdate& step)
{
    ParticleBuffer& particles = step.particles;
    for (std::size_t i = 0; i < particles.size(); ++i) {
        particles.sizes[i] = particles.startSizes[i]
                             * std::max(0.0f, evaluate(module.curve, particles.lifeFraction(i)));
    }
}

void updateParticles(const RotationOverLifetimeModule& module, ParticleUpdate& step)
{
    ParticleBuffer& particles = step.particles;
    for (std::size_t i = 0; i < particles.size(); ++i) {
        particles.rotations[i] += glm::radians(lifetimeValue(module.speed, particles, i, Salt::Spin))
                                  * step.deltaSeconds;
    }
}

void updateParticles(const SpriteSheetModule& module, ParticleUpdate& step)
{
    ParticleBuffer& particles = step.particles;
    const int frames = std::max(module.columns, 1) * std::max(module.rows, 1);
    for (std::size_t i = 0; i < particles.size(); ++i) {
        const float passed = lifetimeValue(module.frame, particles, i, Salt::Frame) * module.cycles;
        // Доля внутри текущего прохода по кадрам; конец прохода - последний кадр, а не снова первый.
        float share = passed - std::floor(passed);
        if (share == 0.0f && passed > 0.0f) {
            share = 1.0f;
        }
        particles.frames[i] = std::min(std::floor(share * static_cast<float>(frames)), static_cast<float>(frames - 1));
    }
}

} // namespace yqlora
