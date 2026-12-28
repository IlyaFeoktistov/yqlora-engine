#include "yqlora/math/Random.hpp"
#include "yqlora/particles/MeshSurfaces.hpp"
#include "yqlora/particles/ParticleBuffer.hpp"
#include "yqlora/particles/ParticleSteps.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <cmath>

namespace yqlora {

namespace {

constexpr Vec3 kShapeAxis{0.0f, 1.0f, 0.0f};
constexpr float kHalf = 0.5f;

struct ShapePoint {
    Vec3 position{0.0f};
    Vec3 direction = kShapeAxis;
};

// Расстояние от центра в шаре: равномерно по объёму слоя от
// (1 - thickness) * radius до radius (объём растёт как куб радиуса).
float ballDistance(float radius, float thickness, Random& random)
{
    const float inner = 1.0f - glm::clamp(thickness, 0.0f, 1.0f);

    return radius * std::cbrt(glm::mix(inner * inner * inner, 1.0f, random.unit()));
}

// То же в круге: площадь растёт как квадрат радиуса.
float diskDistance(float radius, float thickness, Random& random)
{
    const float inner = 1.0f - glm::clamp(thickness, 0.0f, 1.0f);

    return radius * std::sqrt(glm::mix(inner * inner, 1.0f, random.unit()));
}

ShapePoint ball(const ShapeModule& module, Random& random, bool upperHalf)
{
    Vec3 direction = random.onUnitSphere();
    if (upperHalf) {
        direction.y = std::abs(direction.y);
    }

    return {direction * ballDistance(module.radius, module.radiusThickness, random), direction};
}

// Конус: точка в круге основания; направление отклоняется от оси наружу
// тем сильнее, чем дальше точка от центра, до angle на краю. Конус без
// радиуса разбрасывает равномерно по телесному углу.
ShapePoint cone(const ShapeModule& module, Random& random)
{
    const float azimuth = glm::radians(module.arc) * random.unit();
    const float distance = diskDistance(module.radius, module.radiusThickness, random);
    const float maxTilt = glm::radians(module.angle);
    const float tilt = module.radius > 0.0f ? maxTilt * distance / module.radius
                                            : std::acos(glm::mix(1.0f, std::cos(maxTilt), random.unit()));
    const Vec3 outward{std::cos(azimuth), 0.0f, std::sin(azimuth)};

    return {outward * distance, kShapeAxis * std::cos(tilt) + outward * std::sin(tilt)};
}

ShapePoint circle(const ShapeModule& module, Random& random)
{
    const float azimuth = glm::radians(module.arc) * random.unit();
    const Vec3 outward{std::cos(azimuth), 0.0f, std::sin(azimuth)};

    return {outward * diskDistance(module.radius, module.radiusThickness, random), outward};
}

ShapePoint box(const ShapeModule& module, Random& random)
{
    const Vec3 share{random.unit() - kHalf, random.unit() - kHalf, random.unit() - kHalf};

    return {share * module.boxSize, kShapeAxis};
}

ShapePoint meshSurface(const ShapeModule& module, ParticleSpawn& step)
{
    if (!step.resources) {
        return {};
    }
    const auto point = step.meshSurfaces.sample(*step.resources, module.mesh.id, step.random);

    return point ? ShapePoint{point->position, point->normal} : ShapePoint{};
}

ShapePoint splinePoint(ParticleSpawn& step)
{
    if (!step.spline) {
        return {};
    }
    const auto point = (*step.spline)(step.random.unit());

    return point ? ShapePoint{point->position, point->direction} : ShapePoint{};
}

ShapePoint sample(const ShapeModule& module, ParticleSpawn& step)
{
    Random& random = step.random;
    switch (module.shape) {
    case ParticleShape::Point: return {};
    case ParticleShape::Sphere: return ball(module, random, false);
    case ParticleShape::Hemisphere: return ball(module, random, true);
    case ParticleShape::Cone: return cone(module, random);
    case ParticleShape::Box: return box(module, random);
    case ParticleShape::Circle: return circle(module, random);
    case ParticleShape::Edge: return {{random.range(-module.radius, module.radius), 0.0f, 0.0f}, kShapeAxis};
    case ParticleShape::Mesh: return meshSurface(module, step);
    case ParticleShape::Spline: return splinePoint(step);
    }

    return {};
}

} // namespace

void spawnParticles(const ShapeModule& module, ParticleSpawn& step)
{
    for (std::size_t i = step.first; i < step.particles.size(); ++i) {
        ShapePoint point = sample(module, step);
        if (module.randomDirection > 0.0f) {
            const Vec3 mixed = glm::mix(point.direction, step.random.onUnitSphere(), module.randomDirection);
            const float length = glm::length(mixed);
            point.direction = length > 0.0f ? mixed / length : kShapeAxis;
        }
        step.particles.positions[i] = point.position;
        step.directions[i - step.first] = point.direction;
    }
}

} // namespace yqlora
