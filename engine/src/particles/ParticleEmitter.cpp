#include "yqlora/particles/ParticleEmitter.hpp"

#include "yqlora/particles/ParticleSimulation.hpp"
#include "yqlora/particles/ParticleSystem.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <random>

namespace yqlora {

namespace {

Scene* sceneOf(const Component& component)
{
    return component.owner() ? component.owner()->scene() : nullptr;
}

ParticleSystem* systemOf(const Component& component)
{
    Scene* scene = sceneOf(component);

    return scene ? scene->system<ParticleSystem>() : nullptr;
}

} // namespace

ParticleEmitter::ParticleEmitter()
    : m_simulation(std::make_unique<ParticleSimulation>())
{
}

ParticleEmitter::~ParticleEmitter() = default;

void ParticleEmitter::setSimulationSpeed(float speed)
{
    m_simulationSpeed = std::max(speed, 0.0f);
}

ParticleFrame ParticleEmitter::frame() const
{
    ParticleFrame result;
    if (const auto* node = dynamic_cast<const Node3D*>(owner())) {
        result.nodeWorld = node->worldMatrix();
    }
    if (Scene* scene = sceneOf(*this)) {
        const PhysicsWorld* physics = scene->system<PhysicsWorld>();
        result.gravity = physics ? physics->gravity() : physicsSettingsOf(scene->services()).gravity();
        result.resources = &scene->services().resources();
    }

    return result;
}

void ParticleEmitter::refreshProgram()
{
    Scene* scene = sceneOf(*this);
    const LoadedData<ParticleEffectData> data = scene && m_effect.id != 0
                                                    ? scene->services().resources().get<ParticleEffectData>(m_effect.id)
                                                    : LoadedData<ParticleEffectData>{};
    if (m_effect.id == m_programEffect && data.revision == m_programRevision) {
        return;
    }
    m_programEffect = m_effect.id;
    m_programRevision = data.revision;
    m_simulation->setProgram(data ? compileParticleEffect(*data.data) : ParticleProgram{});
}

void ParticleEmitter::play()
{
    refreshProgram();
    const std::uint64_t seed = m_seed != 0 ? static_cast<std::uint64_t>(static_cast<std::uint32_t>(m_seed))
                                           : std::random_device{}();
    m_simulation->play(seed, m_prewarm, frame());
}

void ParticleEmitter::stop()
{
    m_simulation->stop();
}

void ParticleEmitter::clear()
{
    m_simulation->clear();
}

void ParticleEmitter::emit(int count)
{
    refreshProgram();
    m_simulation->emit(count, frame());
}

bool ParticleEmitter::isPlaying() const
{
    return m_simulation->emitting();
}

bool ParticleEmitter::isAlive() const
{
    return m_simulation->alive();
}

int ParticleEmitter::particleCount() const
{
    return static_cast<int>(m_simulation->particles().size());
}

const ParticleBuffer& ParticleEmitter::particles() const
{
    return m_simulation->particles();
}

Mat4 ParticleEmitter::particlesToWorld() const
{
    if (m_simulation->program().space == ParticleSpace::World) {
        return Mat4(1.0f);
    }
    const auto* node = dynamic_cast<const Node3D*>(owner());

    return node ? node->worldMatrix() : Mat4(1.0f);
}

const Bounds& ParticleEmitter::bounds() const
{
    return m_simulation->bounds();
}

void ParticleEmitter::simulate(float deltaSeconds)
{
    refreshProgram();
    m_simulation->step(deltaSeconds * m_simulationSpeed, frame());
}

void ParticleEmitter::onStart()
{
    if (m_playOnStart) {
        play();
    }
}

void ParticleEmitter::onStop()
{
    m_simulation->stop();
    m_simulation->clear();
}

void ParticleEmitter::onEnterScene()
{
    if (ParticleSystem* system = systemOf(*this)) {
        system->add(*this);
    }
}

void ParticleEmitter::onExitScene()
{
    if (ParticleSystem* system = systemOf(*this)) {
        system->remove(*this);
    }
}

} // namespace yqlora
