#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/particles/ParticleModules.hpp"

#include <cstddef>
#include <span>

namespace yqlora {

class MeshSurfaces;
class Random;
class ResourceCache;
struct ParticleBuffer;

// Остаток дробных частиц модуля рождения между шагами: 2.5 частицы в кадр
// дают попеременно 2 и 3.
struct ParticleEmitCarry {
    float time = 0.0f;
    float distance = 0.0f;
};

// Отрезок цикла эффекта [from, to) секунд, внутри одного цикла, и путь
// узла за него, м.
struct ParticleEmit {
    float from = 0.0f;
    float to = 0.0f;
    float duration = 0.0f;
    float distance = 0.0f;
    ParticleEmitCarry& carry;
    Random& random;
};

// Новые частицы [first, particles.size()). Фигура задаёт положение в осях
// узла и направление (directions), Start - скорость вдоль направления
// (speeds) и остальное; скорость и пространство эффекта сводит симуляция
// после всех модулей. Значения массивов-подсказок и времени рождения - по
// номеру новой частицы, i - first.
struct ParticleSpawn {
    ParticleBuffer& particles;
    std::size_t first = 0;
    std::span<Vec3> directions;
    std::span<float> speeds;
    // Доля длительности эффекта в миг рождения.
    std::span<const float> effectTimes;
    Random& random;
    // nullptr - ресурсов нет (фигура Mesh тогда как Point).
    ResourceCache* resources = nullptr;
    MeshSurfaces& meshSurfaces;
};

// Шаг живых частиц. Тяготение - в пространстве эффекта; extraVelocities -
// скорость поверх своей на этот шаг (VelocityOverLifetime), по номеру частицы.
struct ParticleUpdate {
    ParticleBuffer& particles;
    float deltaSeconds = 0.0f;
    Vec3 gravity{0.0f};
    std::span<Vec3> extraVelocities;
};

// Шаги модулей движка: по функции на то, что модуль делает. Список типов
// (ParticleModuleTypes.cpp) находит их по типу записи.
int emitParticles(const EmissionModule& module, ParticleEmit& step);
void spawnParticles(const ShapeModule& module, ParticleSpawn& step);
void spawnParticles(const StartModule& module, ParticleSpawn& step);
void updateParticles(const GravityModule& module, ParticleUpdate& step);
void updateParticles(const DragModule& module, ParticleUpdate& step);
void updateParticles(const VelocityOverLifetimeModule& module, ParticleUpdate& step);
void updateParticles(const ColorOverLifetimeModule& module, ParticleUpdate& step);
void updateParticles(const SizeOverLifetimeModule& module, ParticleUpdate& step);
void updateParticles(const RotationOverLifetimeModule& module, ParticleUpdate& step);
void updateParticles(const SpriteSheetModule& module, ParticleUpdate& step);

} // namespace yqlora
