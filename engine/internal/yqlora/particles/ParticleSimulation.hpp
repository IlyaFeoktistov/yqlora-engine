#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Random.hpp"
#include "yqlora/particles/MeshSurfaces.hpp"
#include "yqlora/particles/ParticleBuffer.hpp"
#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/particles/ParticleModules.hpp"
#include "yqlora/particles/ParticleSteps.hpp"
#include "yqlora/render/MeshData.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {

class ResourceCache;

// Эффект, готовый к симуляции: значения модулей прочитаны один раз, модули
// стоят в порядке работы (particleModuleTypes), выключенные и неизвестные
// отброшены.
struct ParticleProgram {
    struct Step {
        const ParticleModuleType* type = nullptr;
        ParticleModuleType::Decoded module;
    };

    float duration = kDefaultParticleDuration;
    bool loop = false;
    // 0 - эффекта нет: частицы не рождаются.
    int maxParticles = 0;
    ParticleSpace space = ParticleSpace::World;
    // Сетка кадров текстуры первого включённого SpriteSheet; 1 x 1 без него.
    Vec2 sheetGrid{1.0f};
    // Есть включённый SubEmitter или удары оставляют декали: симуляция
    // пишет события рождения, смерти и ударов (events).
    bool recordsEvents = false;
    std::vector<Step> steps;
};

// Модуль Collision эффекта, удары которого оставляют декали (включён и с
// материалом декали); nullopt - следов нет.
YQLORA_API std::optional<CollisionModule> collisionDecals(const ParticleEffectData& effect);

YQLORA_API ParticleProgram compileParticleEffect(const ParticleEffectData& effect);

// Что симуляции нужно от сцены на шаг: где узел, тяготение мира и ресурсы
// (меши фигуры Mesh; nullptr - без них).
struct ParticleFrame {
    Mat4 nodeWorld{1.0f};
    Vec3 gravity{0.0f};
    ResourceCache* resources = nullptr;
    // Лучи в физический мир для Collision в режиме World; пусто - без мира.
    ParticleRaycast raycast;
    // Точки сплайна узла для фигуры Spline; пусто - сплайна нет.
    ParticleSplineSampler spline;
    // Ветер сцены для модуля Wind; пусто - ветра нет.
    ParticleWindSampler wind;
};

// Частицы одного эмиттера и его часы: рождение по модулям, шаг живых,
// смерть по времени жизни. О сцене не знает: всё нужное приходит в
// ParticleFrame, поэтому её же гоняет предпросмотр редактора. С одним
// зерном и одними шагами частицы одни и те же.
class YQLORA_API ParticleSimulation {
public:
    // Живые частицы остаются; остатки дробных рождений сбрасываются.
    void setProgram(ParticleProgram program);

    const ParticleProgram& program() const
    {
        return m_program;
    }

    // Цикл с начала, частицы рождаются; живые остаются. prewarm у
    // повторяющегося эффекта сразу проигрывает один цикл (костёр уже горит).
    void play(std::uint64_t seed, bool prewarm, const ParticleFrame& frame);

    // Новые не рождаются, живые доживают.
    void stop()
    {
        m_emitting = false;
    }

    void clear();

    // count частиц сразу, в нынешнем положении узла.
    void emit(int count, const ParticleFrame& frame);

    // count частиц сразу в точке position мира (узел - там, без поворота),
    // к их скорости прибавляется velocity: так рождает вложенный эмиттер.
    void emitAt(int count, const Vec3& position, const Vec3& velocity, const ParticleFrame& frame);

    // Часы с начала и новое зерно, без рождения: симуляция вложенного
    // эмиттера, которая рождает только по emitAt.
    void reset(std::uint64_t seed);

    // События последнего step или emit (только с recordsEvents).
    std::span<const ParticleEvent> events() const
    {
        return m_events;
    }

    void step(float deltaSeconds, const ParticleFrame& frame);

    bool emitting() const
    {
        return m_emitting;
    }

    // Рождает или есть живые частицы.
    bool alive() const
    {
        return m_emitting || !m_particles.empty();
    }

    const ParticleBuffer& particles() const
    {
        return m_particles;
    }

    // Секунды от начала нынешнего цикла.
    float time() const
    {
        return m_time;
    }

    // Границы живых частиц в мире с их размером (отсечение, выбор в
    // редакторе); без частиц - точка узла. По последнему шагу.
    const Bounds& bounds() const
    {
        return m_bounds;
    }

private:
    // Рождение за шаг длиной deltaSeconds по модулям рождения, отрезками
    // внутри циклов.
    void emitOver(float deltaSeconds, const ParticleFrame& frame);

    // Отрезок рождения: частицы родились за [birthFrom, birthTo] секунд от
    // начала шага длиной deltaSeconds, во время эффекта [effectFrom, effectTo].
    struct Birth {
        float deltaSeconds = 0.0f;
        float birthFrom = 0.0f;
        float birthTo = 0.0f;
        float effectFrom = 0.0f;
        float effectTo = 0.0f;
    };

    void spawn(int count, const Birth& birth, const ParticleFrame& frame);
    void updateBounds(const ParticleFrame& frame);

    ParticleProgram m_program;
    ParticleBuffer m_particles;
    Random m_random;
    float m_time = 0.0f;
    // С начала игры, без возврата на новом цикле: время течения шума.
    float m_elapsed = 0.0f;
    bool m_emitting = false;
    // По шагу программы: остаток дробных рождений.
    std::vector<ParticleEmitCarry> m_carries;
    // Где узел был в конце прошлого шага: отсюда путь для рождения на метр и
    // точки рождения внутри шага.
    Mat4 m_lastWorld{1.0f};
    bool m_hasLastWorld = false;
    MeshSurfaces m_meshSurfaces;
    Bounds m_bounds;
    std::vector<ParticleEvent> m_events;

    // Рабочие массивы шага, чтобы не выделять память каждый кадр.
    std::vector<Vec3> m_extraVelocities;
    std::vector<Vec3> m_directions;
    std::vector<float> m_speeds;
    std::vector<float> m_effectTimes;
    std::vector<float> m_births;
};

} // namespace yqlora
