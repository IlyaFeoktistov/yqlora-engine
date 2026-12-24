#include "yqlora/core/EngineServices.hpp"
#include "yqlora/particles/ParticleEmitter.hpp"
#include "yqlora/particles/ParticleSimulation.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

void extractParticles(const Scene& scene, FrameMaterials& materials, FrameData& frame)
{
    ResourceCache& resources = scene.services().resources();
    for (const ParticleEmitter* emitter : scene.components<ParticleEmitter>()) {
        const auto* node = dynamic_cast<const Node3D*>(emitter->owner());
        const ParticleBuffer& particles = emitter->particles();
        if (!node || !emitter->activeAndEnabled() || particles.empty()) {
            continue;
        }
        const LoadedData<ParticleEffectData> effect = resources.get<ParticleEffectData>(emitter->effect().id);
        if (!effect) {
            continue;
        }
        ParticleDrawItem item{
            .material = materials.particle(effect.data->material.id),
            .render = effect.data->render,
            .model = emitter->particlesToWorld(),
            .bounds = emitter->bounds(),
            .sheetGrid = emitter->simulation().program().sheetGrid,
            .stretch = effect.data->stretch,
            .firstInstance = static_cast<std::uint32_t>(frame.particleInstances.size()),
            .instanceCount = static_cast<std::uint32_t>(particles.size()),
            .layer = node->layer(),
            .node = node->id(),
        };
        if (effect.data->texture.id != 0) {
            MaterialOverrides picture;
            picture.setTexture(kParticleTextureSlot, {effect.data->texture.id});
            item.overrides = materials.addOverrides(item.material, picture);
        }
        if (item.render == ParticleRender::Mesh) {
            const LoadedData<MeshData> mesh = resources.get<MeshData>(effect.data->mesh.id);
            if (!mesh) {
                continue;
            }
            item.mesh = mesh.data;
            item.meshId = effect.data->mesh.id;
            item.meshRevision = mesh.revision;
        }
        for (std::size_t i = 0; i < particles.size(); ++i) {
            frame.particleInstances.push_back({
                .positionSize = Vec4(particles.positions[i], particles.sizes[i]),
                .color = particles.colors[i],
                .velocityRotation = Vec4(particles.velocities[i], particles.rotations[i]),
                .frameLife = Vec4(particles.frames[i], particles.lifeFraction(i), 0.0f, 0.0f),
            });
        }
        frame.particles.push_back(item);
    }
}

} // namespace yqlora
