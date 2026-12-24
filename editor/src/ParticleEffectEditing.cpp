#include "yqlora/editor/ParticleEffectEditing.hpp"

#include <algorithm>

namespace yqlora::editor {

std::vector<const ParticleModuleType*> modulesToAdd(const ParticleEffectData& effect)
{
    std::vector<const ParticleModuleType*> result;
    for (const ParticleModuleType& type : particleModuleTypes()) {
        const bool present = std::ranges::any_of(effect.modules, [&](const ParticleModule& module) {
            return module.type == type.name;
        });
        if (!present) {
            result.push_back(&type);
        }
    }

    return result;
}

std::size_t addModule(ParticleEffectData& effect, const ParticleModuleType& type)
{
    ParticleModule module;
    module.type = std::string(type.name);
    module.fields = type.defaults();
    effect.modules.push_back(std::move(module));

    return effect.modules.size() - 1;
}

void removeModule(ParticleEffectData& effect, std::size_t index)
{
    if (index < effect.modules.size()) {
        effect.modules.erase(effect.modules.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

const ParticleModuleType* moduleType(const ParticleEffectData& effect, std::size_t index)
{
    if (index >= effect.modules.size() || !effect.modules[index].unknownSource.empty()) {
        return nullptr;
    }

    return findParticleModuleType(effect.modules[index].type);
}

} // namespace yqlora::editor
