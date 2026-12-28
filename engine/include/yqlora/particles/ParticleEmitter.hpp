#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Random.hpp"
#include "yqlora/particles/ParticleBuffer.hpp"
#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/particles/ParticleModules.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/scene/Component.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

class ParticleSimulation;
struct ParticleFrame;

// Источник частиц на узле: какой эффект (.yparticles), играет ли, свои
// живые частицы. Частицы шагает ParticleSystem после onUpdate скриптов, по
// времени игры: пауза и шкала времени действуют. Шагает только копия Play.
class YQLORA_API ParticleEmitter final : public Component {
public:
    YQLORA_TYPE(ParticleEmitter, Component)

    ParticleEmitter();
    ~ParticleEmitter() override;

    Ref<ParticleEffectData> effect() const
    {
        return m_effect;
    }

    void setEffect(Ref<ParticleEffectData> effect)
    {
        m_effect = effect;
    }

    // Играть с начала игры (onStart).
    bool playOnStart() const
    {
        return m_playOnStart;
    }

    void setPlayOnStart(bool play)
    {
        m_playOnStart = play;
    }

    // Зерно случайных значений: одно зерно - одни и те же частицы при одних
    // и тех же шагах. 0 - новое зерно при каждом play.
    int seed() const
    {
        return m_seed;
    }

    void setSeed(int seed)
    {
        m_seed = seed;
    }

    // Множитель времени частиц этого эмиттера поверх времени игры.
    float simulationSpeed() const
    {
        return m_simulationSpeed;
    }

    void setSimulationSpeed(float speed);

    // Повторяющийся эффект начинает так, будто уже отыграл один цикл.
    bool prewarm() const
    {
        return m_prewarm;
    }

    void setPrewarm(bool prewarm)
    {
        m_prewarm = prewarm;
    }

    // Цикл эффекта с начала; живые частицы остаются.
    void play();
    // Новые частицы не рождаются, живые доживают.
    void stop();
    // Убирает все живые частицы сразу.
    void clear();
    // count частиц сразу, в нынешнем положении узла, и без play.
    void emit(int count);

    // Рождает частицы.
    bool isPlaying() const;
    // Рождает или есть живые частицы: эффект ещё виден.
    bool isAlive() const;
    int particleCount() const;

    // Живые частицы в пространстве эффекта.
    const ParticleBuffer& particles() const;

    // Из пространства частиц в мир: единичная у World, мировая матрица узла у Local.
    Mat4 particlesToWorld() const;

    // Границы живых частиц в мире, по последнему шагу.
    const Bounds& bounds() const;

    // Шаг частиц на deltaSeconds (до simulationSpeed): в Play его делает
    // ParticleSystem, в редакторе - предпросмотр выбранного эмиттера.
    void advance(float deltaSeconds);

    // Симуляция с её программой: для кода движка (отрисовка, предпросмотр).
    const ParticleSimulation& simulation() const
    {
        return *m_simulation;
    }

    // Частицы вложенного эмиттера (SubEmitter): его эффект и симуляция,
    // частицы - в мире.
    struct SubParticles {
        ResourceId effect = 0;
        const ParticleSimulation* simulation = nullptr;
    };

    std::vector<SubParticles> subParticles() const;

protected:
    void onStart() override;
    void onStop() override;
    void onEnterScene() override;
    void onExitScene() override;

private:
    // Программа из нынешней ревизии эффекта и вложенные эмиттеры по его
    // модулям SubEmitter.
    void refreshProgram();
    void refreshSubEmitters(const ParticleEffectData* effect);
    // Шаг вложенных эмиттеров и рождение их частиц по событиям основной симуляции.
    void advanceSubEmitters(float deltaSeconds, const ParticleFrame& frame);
    // Декали в точках ударов основной симуляции (модуль Collision с декалью).
    void spawnDecals(float deltaSeconds);
    ParticleFrame frame() const;

    Ref<ParticleEffectData> m_effect;
    bool m_playOnStart = true;
    int m_seed = 0;
    float m_simulationSpeed = 1.0f;
    bool m_prewarm = false;

    std::unique_ptr<ParticleSimulation> m_simulation;
    // Симуляции модулей SubEmitter эффекта, по порядку модулей.
    struct SubEmitter;
    std::vector<std::unique_ptr<SubEmitter>> m_subEmitters;
    // Зерно последнего play: от него зёрна вложенных эмиттеров.
    std::uint64_t m_seedUsed = 0;
    // Модуль Collision, удары которого оставляют декали; сколько декалей
    // эмиттер ещё может поставить (копится по decalsPerSecond).
    std::optional<CollisionModule> m_collisionDecals;
    float m_decalAllowance = 0.0f;
    Random m_decalRandom;
    ResourceId m_programEffect = 0;
    std::uint64_t m_programRevision = 0;
};

} // namespace yqlora
