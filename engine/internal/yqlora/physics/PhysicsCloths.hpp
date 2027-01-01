#pragma once

// Только для кода движка, который включает Jolt (Jolt.h - раньше этого файла).

#include "yqlora/math/Math.hpp"
#include "yqlora/physics/ClothMesh.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/SoftBody/SoftBodyContactListener.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

namespace JPH {

class PhysicsSystem;
class TempAllocator;

} // namespace JPH

namespace yqlora {

class Cloth;
class PhysicsBodies;
class PhysicsMaterialCache;
class Scene;

// Ткани мира сцены (Cloth): у каждой своё мягкое тело Jolt из частиц её
// меша отрисовки (ClothMesh). Закреплённые вершины ведёт скиннинг мягкого
// тела Jolt: суставы - узел ткани и узлы её якорей, вес 0 - вершина
// кинематическая, между 0 и 1 - она не дальше своего расстояния от места у
// якоря. После шага частицы ставят вершины меша из кода, который рисует
// MeshRenderer ткани. Мягкие тела есть только в идущей сцене. Заодно
// фильтр касаний мягких тел: слои ткани и персонажи.
class PhysicsCloths final : public JPH::SoftBodyContactListener {
public:
    PhysicsCloths(
        Scene& scene,
        JPH::PhysicsSystem& system,
        PhysicsBodies& bodies,
        PhysicsMaterialCache& materials,
        JPH::TempAllocator& allocator
    );
    ~PhysicsCloths() override;

    PhysicsCloths(const PhysicsCloths&) = delete;
    PhysicsCloths& operator=(const PhysicsCloths&) = delete;

    // Ткань вошла в сцену или её тело нужно построить заново.
    void changed(Cloth& cloth);
    // Значения, которые применяются к готовому телу.
    void tuned(Cloth& cloth);
    void left(const Cloth& cloth);

    // Строит, перестраивает и убирает тела (участие в игре, меш, слой).
    void sync();
    // Перед шагом: закреплённые вершины - к якорям, фильтры касаний.
    void beforeStep();
    // После шага: положения частиц.
    void afterStep();
    // Меши тканей - положение между двумя последними шагами (fraction - доля шага).
    void interpolate(float fraction);

    void teleport(const Cloth& cloth);
    void addImpulse(const Cloth& cloth, const Vec3& position, const Vec3& impulse, float radius);
    int vertexCount(const Cloth& cloth) const;
    Vec3 vertexPosition(const Cloth& cloth, int vertex) const;

    std::size_t softBodyCount() const;

    JPH::SoftBodyValidateResult OnSoftBodyContactValidate(
        const JPH::Body& softBody,
        const JPH::Body& otherBody,
        JPH::SoftBodyContactSettings& settings
    ) override;

private:
    // С чем ткань сталкивается: копия свойств для потоков шага.
    struct Filter {
        LayerMask mask = kAllLayers;
        bool characters = true;
    };

    struct Entry {
        Cloth* cloth = nullptr;
        JPH::BodyID id;
        ClothMesh mesh;
        // Меш отрисовки, из которого построено тело, и его ревизия.
        ResourceId source = 0;
        std::uint64_t sourceRevision = 0;
        int layer = 0;
        // Узлы суставов скиннинга: 0 - узел ткани, дальше - якоря.
        std::vector<NodeId> joints;
        // Мировые матрицы суставов на последнем шаге: сдвиг будит тело.
        std::vector<Mat4> jointWorlds;
        // Частицы в мире после двух последних шагов.
        std::vector<Vec3> previous;
        std::vector<Vec3> current;
        // Мировая матрица узла на последнем шаге: от неё считает teleport.
        Mat4 stepNode{1.0f};
        // Меш из кода, который рисует рендерер ткани, и его вершины.
        MeshData drawn;
        ResourceRef runtimeMesh;
        // Матрица узла, с которой меш записан последним; нужно ли писать снова.
        Mat4 drawnNode{1.0f};
        bool stale = true;
        bool dirty = true;
        bool tune = false;
    };

    void build(Entry& entry);
    void destroy(Entry& entry);
    void configure(Entry& entry);
    void releaseMesh(Entry& entry);
    // Мировые матрицы суставов сейчас; ушедший якорь - на последнем месте.
    std::vector<Mat4> jointWorlds(const Entry& entry) const;
    // Скиннинг суставов в их текущем положении; twice - и прошлое положение
    // тоже (без протяжки закреплённых вершин через шаг).
    void skin(Entry& entry, bool twice);
    // Частицы в мире сейчас.
    std::vector<Vec3> particles(const Entry& entry) const;
    const Entry* entryOf(const Cloth& cloth) const;

    Scene& m_scene;
    JPH::PhysicsSystem& m_system;
    PhysicsBodies& m_bodies;
    PhysicsMaterialCache& m_materials;
    JPH::TempAllocator& m_allocator;
    // По ID компонентов: тела строятся в устойчивом порядке.
    std::map<ComponentId, Entry> m_cloths;
    // По ID тел Jolt; перед шагом пишет главный поток, во время шага потоки
    // Jolt только читают.
    std::unordered_map<std::uint32_t, Filter> m_filters;
};

} // namespace yqlora
