#include "yqlora/terrain/Terrain.hpp"

#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/terrain/TerrainSystem.hpp"

#include <algorithm>

namespace yqlora {

void TerrainSystem::add(Terrain& terrain)
{
    if (std::ranges::find(m_terrains, &terrain) == m_terrains.end()) {
        m_terrains.push_back(&terrain);
    }
}

void TerrainSystem::remove(const Terrain& terrain)
{
    std::erase(m_terrains, &terrain);
}

void Terrain::onEnterScene()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (TerrainSystem* terrains = scene ? scene->system<TerrainSystem>() : nullptr) {
        terrains->add(*this);
    }
}

void Terrain::onExitScene()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (TerrainSystem* terrains = scene ? scene->system<TerrainSystem>() : nullptr) {
        terrains->remove(*this);
    }
}

} // namespace yqlora
