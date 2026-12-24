#include "yqlora/particles/ParticleEffect.hpp"

#include "yqlora/resource/ResourceReferences.hpp"

#include <algorithm>

namespace yqlora {

ParticleEffectData sanitized(ParticleEffectData effect)
{
    effect.duration = std::max(effect.duration, kMinParticleDuration);
    effect.maxParticles = std::clamp(effect.maxParticles, 0, kMaxParticlesLimit);

    return effect;
}

// Материал и меш эффекта и ресурсы в полях модулей (меш фигуры).
void particleEffectReferences(const void* data, const ReferenceContext& /*context*/, std::vector<ResourceId>& out)
{
    const auto& effect = *static_cast<const ParticleEffectData*>(data);
    collectResourceIds(PropertyStorage<ParticleEffectData>::store(effect), out);
    for (const ParticleModule& module : effect.modules) {
        collectResourceIds(module.fields, out);
    }
}

} // namespace yqlora
