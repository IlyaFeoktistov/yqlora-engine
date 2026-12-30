#pragma once

// Только для кода движка, который включает Jolt (Jolt.h - раньше этого файла).

#include "yqlora/foliage/FoliageData.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <Jolt/Physics/Body/BodyID.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

namespace JPH {
class PhysicsSystem;
} // namespace JPH

namespace yqlora {

class MeshShapeCache;
class PhysicsBodies;
class PhysicsMaterialCache;
class ResourceCache;
class Scene;

// Столкновения растительности сцены (Foliage): коллайдеры префабов
// экземпляров, по телу на ячейку kFoliageCell в осях XZ мира. Тела видят
// запросы и касания как узел Foliage с номером экземпляра
// (PhysicsBodies::addFoliageBody). Ячейка перестраивается, только когда
// сменились её экземпляры; номера экземпляров в остальных обновляются без
// перестройки формы.
class PhysicsFoliage {
public:
    PhysicsFoliage(
        Scene& scene,
        JPH::PhysicsSystem& system,
        PhysicsBodies& bodies,
        MeshShapeCache& meshShapes,
        PhysicsMaterialCache& materials
    );
    ~PhysicsFoliage();

    PhysicsFoliage(const PhysicsFoliage&) = delete;
    PhysicsFoliage& operator=(const PhysicsFoliage&) = delete;

    // Тела вслед за экземплярами, видами и местом узлов Foliage; ушедшие
    // Foliage теряют тела.
    void sync();

    // Тел ячеек сейчас (тесты, статистика).
    std::size_t bodyCount() const;

private:
    using CellKey = std::pair<int, int>;

    struct Cell {
        JPH::BodyID id;
        // Ключ содержимого: то же - форма та же.
        std::uint64_t content = 0;
    };

    struct Entry {
        std::uint64_t revision = ~std::uint64_t{0};
        std::map<CellKey, Cell> cells;
    };

    void rebuild(ComponentId foliage, Entry& entry);
    void destroy(Cell& cell);

    Scene& m_scene;
    JPH::PhysicsSystem& m_system;
    PhysicsBodies& m_bodies;
    MeshShapeCache& m_meshShapes;
    PhysicsMaterialCache& m_materials;
    ResourceCache& m_resources;
    std::unordered_map<ComponentId, Entry> m_entries;
};

} // namespace yqlora
