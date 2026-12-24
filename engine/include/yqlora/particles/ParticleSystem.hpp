#pragma once

#include "yqlora/scene/SceneSystem.hpp"

#include <span>
#include <vector>

namespace yqlora {

class ParticleEmitter;

// Эмиттеры частиц сцены. В update, после onUpdate скриптов (они успели
// сдвинуть узлы и позвать play, emit), шагает частицы каждого
// участвующего эмиттера.
class YQLORA_API ParticleSystem final : public SceneSystem {
public:
    YQLORA_TYPE(ParticleSystem, SceneSystem)

    explicit ParticleSystem(Scene& scene);
    ~ParticleSystem() override;

    void update(float deltaSeconds) override;

    void add(ParticleEmitter& emitter);
    void remove(const ParticleEmitter& emitter);

    std::span<ParticleEmitter* const> emitters() const
    {
        return m_emitters;
    }

private:
    std::vector<ParticleEmitter*> m_emitters;
};

} // namespace yqlora
