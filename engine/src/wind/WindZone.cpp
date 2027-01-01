#include "yqlora/wind/WindZone.hpp"

#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/wind/WindSystem.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cmath>

namespace yqlora {

namespace {

constexpr float kSecondsPerMinute = 60.0f;
// Медленнее - ветер стоит: порыв не переносится, а турбулентность не плывёт.
constexpr float kStillSpeed = 1e-4f;
// Шум порыва ниже kGustCalm - затишье, выше kGustPeak - порыв в полную силу:
// порывы приходят и уходят, а не дуют всё время вполсилы.
constexpr float kGustCalm = 0.0f;
constexpr float kGustPeak = 0.5f;
// Составляющие берут один шум в точках, разнесённых так далеко, что их
// значения не связаны.
constexpr Vec3 kTurbulenceY{173.0f, 0.0f, 0.0f};
constexpr Vec3 kTurbulenceZ{0.0f, 311.0f, 0.0f};
constexpr Vec3 kGustOffset{0.0f, 0.0f, 457.0f};

NoiseSettings windNoise(int seed)
{
    // Частота 1: масштабы зоны делят координаты сами, так же сделает шейдер.
    return {.kind = NoiseKind::OpenSimplex2, .seed = seed, .frequency = 1.0f};
}

WindSystem* systemOf(const WindZone& zone)
{
    Scene* scene = zone.owner() ? zone.owner()->scene() : nullptr;

    return scene ? scene->system<WindSystem>() : nullptr;
}

} // namespace

WindZone::WindZone()
    : m_noise(windNoise(0))
{
}

void WindZone::setSeed(int seed)
{
    m_noise.setSettings(windNoise(seed));
}

Vec3 WindZone::velocityAt(const Vec3& point, float time) const
{
    const auto* node = static_cast<const Node3D*>(owner());
    const float weight = zoneWeight(shape, *node, point);
    if (weight <= 0.0f || speed == 0.0f) {
        return Vec3(0.0f);
    }
    const Vec3 center = node->worldPosition();
    Vec3 direction = node->worldForward();
    // Поперёк ветра: по ним порыв меняется на ширине gustScale.
    Vec2 across(glm::dot(point, node->worldRight()), glm::dot(point, node->worldUp()));
    if (radial) {
        const Vec3 out = point - center;
        const float distance = glm::length(out);
        direction = distance > 0.0f ? out / distance : Vec3(0.0f);
        // Кольцо вокруг центра - один фронт: порыв идёт волной от центра.
        across = Vec2(0.0f);
    }
    const float magnitude = std::abs(speed);
    const Vec3 flow = direction * speed;
    // Сколько секунд воздух шёл от узла до точки: ниже по ветру тот же порыв
    // приходит позже.
    const float travel = magnitude > kStillSpeed ? glm::dot(point - center, flow) / (magnitude * magnitude) : 0.0f;
    const float minuteRate = gustFrequency / kSecondsPerMinute;
    const Vec3 gustPoint(across / glm::max(gustScale, kMinWindNoiseScale), (time - travel) * minuteRate);
    const float gust = glm::smoothstep(kGustCalm, kGustPeak, m_noise.sample(gustPoint + kGustOffset));
    // Узор турбулентности плывёт с ветром.
    const Vec3 drifted = (point - flow * time) / glm::max(turbulenceScale, kMinWindNoiseScale);
    const Vec3 wander(
        m_noise.sample(drifted),
        m_noise.sample(drifted + kTurbulenceY),
        m_noise.sample(drifted + kTurbulenceZ)
    );

    return weight * (flow * (1.0f + gustStrength * gust) + wander * (turbulence * magnitude));
}

void WindZone::onEnterScene()
{
    if (WindSystem* system = systemOf(*this)) {
        system->add(*this);
    }
}

void WindZone::onExitScene()
{
    if (WindSystem* system = systemOf(*this)) {
        system->remove(*this);
    }
}

} // namespace yqlora
