#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <map>
#include <memory>
#include <vector>

namespace yqlora {

class Terrain;
class TerrainDetailCells;
class WorkerPool;

// Ландшафты сцены: по ним кадр рисует землю, а физика (TR.3) и кисти
// редактора находят её.
class YQLORA_API TerrainSystem final : public SceneSystem {
public:
    YQLORA_TYPE(TerrainSystem, SceneSystem)

    explicit TerrainSystem(Scene& scene);
    ~TerrainSystem() override;

    // В порядке входа в сцену.
    const std::vector<Terrain*>& terrains() const
    {
        return m_terrains;
    }

    // Мелочь ландшафта terrain вокруг точки мира viewer: недостающие ячейки
    // строятся в рабочем потоке, готовые - в ответе. Это кэш отрисовки,
    // поэтому его ведёт и константная система (кадр снимается с
    // константной сцены). nullptr - у ландшафта нет данных или он не в сцене.
    const TerrainDetailCells* detailCells(const Terrain& terrain, const Vec3& viewer) const;
    // Дождаться всех строящихся ячеек мелочи (тесты, снимки).
    void finishDetails() const;

private:
    friend class Terrain;
    void add(Terrain& terrain);
    void remove(const Terrain& terrain);

    std::vector<Terrain*> m_terrains;
    mutable std::map<const Terrain*, std::unique_ptr<TerrainDetailCells>> m_details;
    // Один поток на мелочь сцены: заводится с первой ячейкой.
    mutable std::unique_ptr<WorkerPool> m_workers;
};

} // namespace yqlora
