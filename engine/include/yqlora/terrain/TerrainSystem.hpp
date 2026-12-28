#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <vector>

namespace yqlora {

class Terrain;

// Ландшафты сцены: по ним кадр рисует землю, а физика (TR.3) и кисти
// редактора находят её.
class YQLORA_API TerrainSystem final : public SceneSystem {
public:
    YQLORA_TYPE(TerrainSystem, SceneSystem)

    using SceneSystem::SceneSystem;

    // В порядке входа в сцену.
    const std::vector<Terrain*>& terrains() const
    {
        return m_terrains;
    }

private:
    friend class Terrain;
    void add(Terrain& terrain);
    void remove(const Terrain& terrain);

    std::vector<Terrain*> m_terrains;
};

} // namespace yqlora
