#include "yqlora/editor/ParticlePreview.hpp"

#include "yqlora/particles/ParticleEmitter.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora::editor {

namespace {

void collect(const Node& node, std::vector<ComponentRef<ParticleEmitter>>& out)
{
    for (const ParticleEmitter* emitter : node.getComponents<ParticleEmitter>()) {
        out.push_back({.node = node.id(), .component = emitter->id()});
    }
    for (const auto& child : node.children()) {
        collect(*child, out);
    }
}

} // namespace

void ParticlePreview::setSpeed(float speed)
{
    m_speed = std::clamp(speed, kMinPreviewSpeed, kMaxPreviewSpeed);
}

std::vector<ParticleEmitter*> ParticlePreview::emitters(const Scene& scene) const
{
    std::vector<ParticleEmitter*> result;
    for (const ComponentRef<ParticleEmitter>& ref : m_emitters) {
        if (ParticleEmitter* emitter = scene.find(ref)) {
            result.push_back(emitter);
        }
    }

    return result;
}

int ParticlePreview::particleCount(const Scene& scene) const
{
    int count = 0;
    for (const ParticleEmitter* emitter : emitters(scene)) {
        count += emitter->particleCount();
    }

    return count;
}

void ParticlePreview::stop(const Scene& scene)
{
    for (ParticleEmitter* emitter : emitters(scene)) {
        emitter->stop();
        emitter->clear();
    }
    m_emitters.clear();
}

void ParticlePreview::restart(Scene& scene)
{
    for (ParticleEmitter* emitter : emitters(scene)) {
        emitter->clear();
        emitter->play();
    }
}

void ParticlePreview::update(Scene& scene, const Node* selected, bool playing, float deltaSeconds)
{
    if (playing) {
        selected = nullptr;
    }
    std::vector<ComponentRef<ParticleEmitter>> wanted;
    if (selected) {
        collect(*selected, wanted);
    }
    // Тот же узел, но эмиттер добавили или сняли, - тоже новый предпросмотр.
    if (selected != m_selected || wanted != m_emitters) {
        stop(scene);
        m_selected = selected;
        m_emitters = std::move(wanted);
        restart(scene);
    }
    if (m_paused) {
        return;
    }
    for (ParticleEmitter* emitter : emitters(scene)) {
        if (!emitter->activeAndEnabled()) {
            continue;
        }
        emitter->advance(deltaSeconds * m_speed);
        if (!emitter->isAlive()) {
            emitter->play();
        }
    }
}

} // namespace yqlora::editor
