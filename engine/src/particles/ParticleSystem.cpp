#include "yqlora/particles/ParticleSystem.hpp"

#include "yqlora/particles/ParticleEmitter.hpp"

#include <algorithm>

namespace yqlora {

ParticleSystem::ParticleSystem(Scene& scene)
    : SceneSystem(scene)
{
}

ParticleSystem::~ParticleSystem() = default;

void ParticleSystem::add(ParticleEmitter& emitter)
{
    if (std::ranges::find(m_emitters, &emitter) == m_emitters.end()) {
        m_emitters.push_back(&emitter);
    }
}

void ParticleSystem::remove(const ParticleEmitter& emitter)
{
    std::erase(m_emitters, &emitter);
}

void ParticleSystem::update(float deltaSeconds)
{
    for (ParticleEmitter* emitter : m_emitters) {
        if (emitter->activeAndEnabled()) {
            emitter->simulate(deltaSeconds);
        }
    }
}

} // namespace yqlora
