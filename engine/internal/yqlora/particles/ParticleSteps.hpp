#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/particles/ParticleModules.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <vector>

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

// Точка фигуры Spline на доле share длины сплайна (0..1): положение и
// направление в осях узла эмиттера. Её даёт тот, кто знает сцену (эмиттер
// по сплайну своего узла); пусто - сплайна нет.
struct ParticleShapePoint {
    Vec3 position{0.0f};
    Vec3 direction{0.0f, 1.0f, 0.0f};
};
using ParticleSplineSampler = std::function<std::optional<ParticleShapePoint>(float share)>;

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
    // nullptr - сплайна нет (фигура Spline тогда как Point).
    const ParticleSplineSampler* spline = nullptr;
};

// Попадание луча частицы в мир: точка и нормаль наружу.
struct ParticleHit {
    Vec3 point{0.0f};
    Vec3 normal{0.0f, 1.0f, 0.0f};
};

// Первое попадание отрезка from-to (в мире) в коллайдеры слоёв mask;
// симуляции его даёт тот, кто знает физику (эмиттер). Пусто - мира нет.
using ParticleRaycast = std::function<std::optional<ParticleHit>(const Vec3& from, const Vec3& to, LayerMask mask)>;

// Ветер сцены в точке мира, м/с (WindSystem::velocityAt).
using ParticleWindSampler = std::function<Vec3(const Vec3& worldPoint)>;

// Рождение, смерть или удар частицы - в мире, для вложенных эмиттеров.
struct ParticleEvent {
    ParticleSubEvent kind = ParticleSubEvent::Death;
    Vec3 position{0.0f};
    Vec3 velocity{0.0f};
    // У удара: точка поверхности и её нормаль (мир).
    Vec3 surface{0.0f};
    Vec3 normal{0.0f, 1.0f, 0.0f};
};

// Шаг живых частиц. Тяготение - в пространстве эффекта; extraVelocities -
// скорость поверх своей на этот шаг (VelocityOverLifetime), по номеру
// частицы; toWorld - из пространства частиц в мир; события ударов -
// в events, если он задан.
struct ParticleUpdate {
    ParticleBuffer& particles;
    float deltaSeconds = 0.0f;
    Vec3 gravity{0.0f};
    std::span<Vec3> extraVelocities;
    Mat4 toWorld{1.0f};
    const ParticleRaycast* raycast = nullptr;
    std::vector<ParticleEvent>* events = nullptr;
    // Секунды с начала игры эффекта, без возврата к нулю на новом цикле.
    float time = 0.0f;
    // nullptr - ресурсов нет (общий шум модуля Noise тогда не действует).
    ResourceCache* resources = nullptr;
    // nullptr - ветра нет (модуль Wind не действует).
    const ParticleWindSampler* wind = nullptr;
};

// Шаги модулей движка: по функции на то, что модуль делает. Список типов
// (ParticleModuleTypes.cpp) находит их по типу записи.
int emitParticles(const EmissionModule& module, ParticleEmit& step);
void spawnParticles(const ShapeModule& module, ParticleSpawn& step);
void spawnParticles(const StartModule& module, ParticleSpawn& step);
void updateParticles(const GravityModule& module, ParticleUpdate& step);
void updateParticles(const DragModule& module, ParticleUpdate& step);
void updateParticles(const VelocityOverLifetimeModule& module, ParticleUpdate& step);
void updateParticles(const NoiseModule& module, ParticleUpdate& step);
void updateParticles(const WindModule& module, ParticleUpdate& step);
void updateParticles(const ColorOverLifetimeModule& module, ParticleUpdate& step);
void updateParticles(const SizeOverLifetimeModule& module, ParticleUpdate& step);
void updateParticles(const RotationOverLifetimeModule& module, ParticleUpdate& step);
void updateParticles(const SpriteSheetModule& module, ParticleUpdate& step);
void updateParticles(const CollisionModule& module, ParticleUpdate& step);

} // namespace yqlora
