#include "yqlora/particles/ParticleTypes.hpp"

#include "yqlora/particles/ParticleEmitter.hpp"
#include "yqlora/particles/ParticleSystem.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <string>

namespace yqlora {

void registerParticleTypes(TypeRegistry& registry)
{
    registry.registerSystem<ParticleSystem>();

    registry.registerComponent<ParticleEmitter>()
        .category(std::string(categories::kEffects))
        .guide(std::string(guides::kFireAndSmoke))
        .requiresNode<Node3D>()
        .property("effect", &ParticleEmitter::effect, &ParticleEmitter::setEffect)
        .property("playOnStart", &ParticleEmitter::playOnStart, &ParticleEmitter::setPlayOnStart)
        .property("seed", &ParticleEmitter::seed, &ParticleEmitter::setSeed)
        .property("simulationSpeed", &ParticleEmitter::simulationSpeed, &ParticleEmitter::setSimulationSpeed)
        .min(0.0f)
        .property("prewarm", &ParticleEmitter::prewarm, &ParticleEmitter::setPrewarm)
        .method("play", &ParticleEmitter::play)
        .method("stop", &ParticleEmitter::stop)
        .method("clear", &ParticleEmitter::clear)
        .method("emit", &ParticleEmitter::emit, {{"count"}})
        .method("isPlaying", &ParticleEmitter::isPlaying)
        .method("isAlive", &ParticleEmitter::isAlive)
        .method("particleCount", &ParticleEmitter::particleCount);
}

} // namespace yqlora
