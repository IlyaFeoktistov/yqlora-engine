#include "yqlora/particles/ParticleBuffer.hpp"
#include "yqlora/particles/ParticleSteps.hpp"

#include <glm/geometric.hpp>
#include <glm/matrix.hpp>

#include <limits>
#include <optional>

namespace yqlora {

namespace {

// Радиус частицы - половина стороны её квадрата.
constexpr float kRadiusShare = 0.5f;

struct Contact {
    // Где окажется центр частицы: у поверхности на её радиус.
    Vec3 center{0.0f};
    Vec3 normal{0.0f, 1.0f, 0.0f};
};

// Первая из плоскостей, которую шар радиуса radius пересекает по пути
// from - from + motion, входя со стороны нормали.
std::optional<Contact> planeContact(
    const std::vector<CollisionPlane>& planes,
    const Vec3& from,
    const Vec3& motion,
    float radius
)
{
    std::optional<Contact> first;
    float earliest = std::numeric_limits<float>::max();
    for (const CollisionPlane& plane : planes) {
        const float length = glm::length(plane.normal);
        if (length <= 0.0f) {
            continue;
        }
        const Vec3 normal = plane.normal / length;
        const float before = glm::dot(from - plane.point, normal) - radius;
        const float after = glm::dot(from + motion - plane.point, normal) - radius;
        if (before < 0.0f || after >= 0.0f) {
            continue;
        }
        const float share = before / (before - after);
        if (share < earliest) {
            earliest = share;
            first = Contact{from + motion * share, normal};
        }
    }

    return first;
}

std::optional<Contact> worldContact(
    const ParticleRaycast& raycast,
    LayerMask layers,
    const Vec3& from,
    const Vec3& motion,
    float radius
)
{
    const float length = glm::length(motion);
    // Луч длиннее пути на радиус: шар касается поверхности своим краем.
    const auto hit = raycast(from, from + motion + motion / length * radius, layers);
    if (!hit) {
        return std::nullopt;
    }

    return Contact{hit->point + hit->normal * radius, hit->normal};
}

} // namespace

void updateParticles(const CollisionModule& module, ParticleUpdate& step)
{
    const bool world = module.mode == ParticleCollisionMode::World;
    if (world && (!step.raycast || !*step.raycast)) {
        return;
    }
    ParticleBuffer& particles = step.particles;
    const Mat4 toParticles = glm::inverse(step.toWorld);
    const glm::mat3 axes(step.toWorld);
    const glm::mat3 axesBack(toParticles);
    for (std::size_t i = 0; i < particles.size(); ++i) {
        const Vec3 from = Vec3(step.toWorld * Vec4(particles.positions[i], 1.0f));
        const Vec3 motion = axes * (particles.velocities[i] + step.extraVelocities[i]) * step.deltaSeconds;
        if (glm::dot(motion, motion) <= 0.0f) {
            continue;
        }
        const float radius = particles.sizes[i] * kRadiusShare * module.radiusScale;
        const std::optional<Contact> contact = world ? worldContact(*step.raycast, module.layers, from, motion, radius)
                                                     : planeContact(module.planes, from, motion, radius);
        if (!contact) {
            continue;
        }
        const Vec3 velocity = axes * particles.velocities[i];
        const Vec3 along = glm::dot(velocity, contact->normal) * contact->normal;
        const Vec3 bounced = (velocity - along) * (1.0f - module.dampen) - along * module.bounce;
        particles.velocities[i] = axesBack * bounced;
        // Шаг после модулей сдвинет частицу на (скорость + добавка) * dt:
        // ставим её так, чтобы она пришла ровно в точку касания.
        const Vec3 landing = Vec3(toParticles * Vec4(contact->center, 1.0f));
        particles.positions[i] = landing - (particles.velocities[i] + step.extraVelocities[i]) * step.deltaSeconds;
        particles.ages[i] += particles.lifetimes[i] * module.lifetimeLoss;
        if (step.events) {
            step.events->push_back({
                .kind = ParticleSubEvent::Collision,
                .position = contact->center,
                .velocity = bounced,
                .surface = contact->center - contact->normal * radius,
                .normal = contact->normal,
            });
        }
    }
}

} // namespace yqlora
