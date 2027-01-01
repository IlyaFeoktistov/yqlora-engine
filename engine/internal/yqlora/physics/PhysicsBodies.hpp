#pragma once

// Только для кода движка, который включает Jolt (Jolt.h - раньше этого файла).

#include "yqlora/core/WarnOnce.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/Collision.hpp"
#include "yqlora/physics/JoltShapes.hpp"
#include "yqlora/physics/JoltTerrain.hpp"
#include "yqlora/physics/PhysicsQuery.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <Jolt/Physics/Body/AllowedDOFs.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Body/MotionType.h>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace JPH {

class BodyInterface;

} // namespace JPH

namespace yqlora {

class Collider;
class MeshShapeCache;
class PhysicsMaterialCache;
class Node;
class Node3D;
class ResourceCache;
class RigidBody;
class Scene;
class Terrain;

// Коллайдер тела: компонент и его узел.
struct BodyPart {
    ComponentId collider = 0;
    NodeId node = 0;
};

// Чья сторона касания: узел-хозяин тела и коллайдер; trigger - датчик
// коллайдера-триггера; link - номер звена цепи тел (у звена коллайдера нет).
struct ContactSide {
    NodeId owner = 0;
    BodyPart part;
    bool trigger = false;
    int link = kNoLink;
    // Экземпляр растительности (тело ячейки Foliage); иначе kNoInstance.
    int instance = kNoInstance;
};

// Тела Jolt вслед за деревом сцены. Хозяин тела - узел: с RigidBody (тело
// из коллайдеров узла и потомков до следующего RigidBody) или с
// коллайдерами без RigidBody над ними (неявное неподвижное тело из
// коллайдеров этого узла). Изменения отмечаются сразу, а тела
// перестраиваются в flush, перед шагом. Устройство - docs/architecture/physics.md.
class PhysicsBodies {
public:
    PhysicsBodies(
        Scene& scene,
        JPH::BodyInterface& bodies,
        MeshShapeCache& meshShapes,
        PhysicsMaterialCache& materials
    );
    ~PhysicsBodies();

    PhysicsBodies(const PhysicsBodies&) = delete;
    PhysicsBodies& operator=(const PhysicsBodies&) = delete;

    // В ветке node мог смениться хозяин коллайдеров или состав тел.
    void branchChanged(const Node& node);
    // Коллайдер уходит из сцены: его тело перестроится.
    void colliderLeft(const Collider& collider);
    // RigidBody уходит из сцены: коллайдеры под ним достанутся телу выше или
    // станут неподвижными.
    void rigidBodyLeft(const RigidBody& body);

    // Перестраивает изменённые тела и те, у которых дочерний коллайдер
    // сдвинулся относительно узла тела, сменился масштаб узла тела или
    // перевыгружен меш коллайдера; сменился материал по умолчанию в
    // настройках - все тела.
    void flush();

    // Перед шагом: узлы, сдвинутые кодом или редактором, переносят свои тела
    // (кинематические - целью шага stepSeconds).
    void beforeStep(float stepSeconds);
    // После шага: динамические тела пишут положение в узлы (без сглаживания).
    void afterStep();
    // Ставит тело узла owner и его датчики туда, где сейчас узел, сразу, без
    // шага (перенос из кода).
    void place(NodeId owner);
    // Ставит так тела всех сдвинутых узлов: для запросов в сцене, которая
    // не шагает (редактор).
    void placeMoved();
    // Сглаженные динамические тела пишут в узлы положение между двумя
    // последними шагами; fraction - доля шага, см. GameTime::fixedStepFraction.
    void interpolate(float fraction);

    std::size_t bodyCount() const
    {
        return m_bodies.size();
    }

    const Scene& scene() const
    {
        return m_scene;
    }

    // Сторона касания тела Jolt joltId (BodyID::GetIndexAndSequenceNumber)
    // по номеру коллайдера part (bodyPartOf); nullopt - тела уже нет.
    std::optional<ContactSide> sideOf(std::uint32_t joltId, std::uint32_t part) const;
    // Узел-хозяин тела Jolt joltId; 0 - тела нет.
    NodeId ownerOf(std::uint32_t joltId) const;
    // Хозяин тела Jolt joltId - узел root или узел в его ветке (тела
    // рэгдолла под персонажем).
    bool ownedWithin(std::uint32_t joltId, NodeId root) const;

    // Тело стороны касания есть и не движется (спит или неподвижно): Jolt о
    // его касаниях молчит, но они продолжаются.
    bool resting(const ContactSide& side) const;

    // Будит тело коллайдера, если оно подвижное.
    void wake(ComponentId collider);

    // Будит все подвижные тела: сменились значения их материалов.
    void wakeAll();

    // Растёт, когда неподвижные тела появляются, уходят, перестраиваются или
    // их переносят: геометрию для звука пора собрать заново.
    std::uint64_t staticRevision() const
    {
        return m_staticRevision;
    }

    // Треугольники неподвижных тел на слоях mask, в мире, с материалом их
    // коллайдера.
    void forEachStaticTriangle(
        LayerMask mask,
        const std::function<void(const StaticTriangle&)>& visit,
        float heightFieldCell = 0.0f,
        bool withMoved = true
    ) const;
    void forEachMovedStatic(LayerMask mask, const std::function<void(NodeRef, const Pose&)>& visit) const;
    // В осях тела.
    void forEachBodyTriangle(NodeId owner, const std::function<void(const StaticTriangle&)>& visit) const;

    // Тело узла-хозяина; невалидный ID, если у узла тела нет.
    JPH::BodyID bodyOf(NodeId owner) const;

    // Внутреннее тело персонажа узла owner (PhysicsCharacters): касания и
    // попадания в него - касания и попадания в этот узел, без коллайдера.
    void addCharacterBody(JPH::BodyID id, NodeId owner);
    void removeCharacterBody(JPH::BodyID id);
    // Внутреннее ли это тело персонажа (потоки шага только читают).
    bool isCharacterBody(std::uint32_t joltId) const;

    // Мягкое тело ткани на узле owner (PhysicsCloths): попадания в него -
    // в этот узел, без коллайдера.
    void addSoftBody(JPH::BodyID id, NodeId owner);
    void removeSoftBody(JPH::BodyID id);

    // Тело звена link цепи chain на узле owner (PhysicsChains): касания и
    // попадания в него - в этот узел с номером звена.
    void addChainLink(JPH::BodyID id, NodeId owner, ComponentId chain, int link);
    void removeChainLink(JPH::BodyID id);
    // Тело ячейки растительности на узле owner (PhysicsFoliage): касания и
    // попадания в него - в этот узел с номером экземпляра части формы;
    // instances - номер экземпляра по номеру части.
    void addFoliageBody(JPH::BodyID id, NodeId owner, std::vector<std::uint32_t> instances);
    // Номера экземпляров частей сменились (экземпляры до них убрали), а
    // форма та же.
    void setFoliageInstances(JPH::BodyID id, std::vector<std::uint32_t> instances);
    void removeFoliageBody(JPH::BodyID id);

    // Цепь и номер звена тела Jolt joltId; nullopt - это не звено.
    std::optional<std::pair<ComponentId, int>> chainLinkOf(std::uint32_t joltId) const;

    // Зовётся перед тем, как тело Jolt уходит из мира (перестройка,
    // удаление): скрепления и транспорт, которые на него ссылаются,
    // снимаются раньше. Возвращает номер для removeBodyRemovedListener.
    int addBodyRemovedListener(std::function<void(JPH::BodyID)> listener);
    void removeBodyRemovedListener(int handle);

private:
    // Датчик коллайдера-триггера: своё кинематическое тело на месте
    // коллайдера, offset - от положения тела хозяина.
    struct Sensor {
        JPH::BodyID id;
        BodyPart part;
        Pose offset;
    };

    // Меш, из которого коллайдер приготовил форму: другой меш (рендерер
    // сменил меш из кода) или новая ревизия - тело перестраивается.
    struct MeshUse {
        ComponentRef<Collider> collider;
        ResourceId mesh = 0;
        std::uint64_t revision = 0;
    };

    // Земля ландшафта, из которой коллайдер приготовил форму. Другой ресурс
    // или материалы слоёв - тело перестраивается; правки из кода форма
    // догоняет на месте по журналу правок.
    struct TerrainUse {
        ComponentRef<Collider> collider;
        ComponentRef<Terrain> terrain;
        JPH::Ref<JPH::HeightFieldShape> shape;
        std::uint64_t resource = 0;
        std::uint64_t edits = 0;
        std::vector<const JPH::PhysicsMaterial*> materials;
        Vec3 scale{1.0f};
    };

    struct Body {
        // Невалидный - у хозяина только триггеры.
        JPH::BodyID id;
        JPH::EMotionType motion = JPH::EMotionType::Static;
        bool interpolation = false;
        // Глубина узла в дереве: родительские тела пишутся раньше дочерних.
        int depth = 0;
        // Положение, которое тело последним записало в узел или взяло у узла:
        // отличие от него - узел сдвинули кодом или редактором.
        Pose remembered;
        // Два последних шага - для сглаживания.
        Pose previous;
        Pose current;
        // Сглаженное положение, записанное последним: то же - писать нечего.
        Pose lastTarget;
        // Ревизии трансформов между дочерними коллайдерами и узлом тела.
        std::vector<std::uint64_t> childRevisions;
        // Масштаб осей узла тела: он в размерах фигур.
        Vec3 scale{1.0f};
        // Меши коллайдеров и ревизии, из которых готовились их формы.
        std::vector<MeshUse> meshRevisions;
        std::vector<TerrainUse> terrains;
        // Коллайдеры формы по номерам частей (PlacedShape::part).
        std::vector<BodyPart> parts{};
        // Номер коллайдера, если форма не составная.
        std::uint32_t solePart = 0;
        std::vector<Sensor> sensors{};
        // Неподвижное тело, которое уже сдвигали: из неподвижного мира звука
        // оно ушло в подвижные меши.
        bool movedStatic = false;

        // Тело встало в pose без движения: сглаживать не от чего.
        void settle(const Pose& pose)
        {
            previous = pose;
            current = pose;
            lastTarget = pose;
        }
    };

    // Триггер, для которого строится датчик.
    struct PendingSensor {
        PlacedShape placed;
        BodyPart part;
        Pose offset;
        bool detectStatic = false;
    };

    enum class JoltBodyKind : std::uint8_t {
        Body,
        Sensor,
        Character,
        ChainLink,
        Foliage,
        SoftBody,
    };

    // Хозяин тела Jolt и что это за тело; у звена - его цепь и номер.
    struct JoltBodyOwner {
        NodeId owner = 0;
        JoltBodyKind kind = JoltBodyKind::Body;
        int link = kNoLink;
        ComponentId chain = 0;
    };

    // Что собрано из коллайдеров тела: фигуры тела, их коллайдеры,
    // триггеры для датчиков и меши с ревизиями.
    struct CollectedShapes {
        std::vector<PlacedShape> shapes;
        std::vector<BodyPart> parts;
        std::vector<PendingSensor> triggers;
        std::vector<MeshUse> meshes;
        std::vector<TerrainUse> terrains;
    };

    void rebuild(NodeId owner);
    // Материалы слоёв ландшафта data по порядку слоёв: свой у слоя, иначе
    // материал коллайдера collider.
    std::vector<const JPH::PhysicsMaterial*> terrainMaterials(const TerrainData& data, const Collider& collider);
    // Форма земли use догоняет правки ландшафта на месте; false - не
    // догнать, тело надо перестроить.
    bool catchUpTerrain(const Body& body, TerrainUse& use);
    // Фигуры коллайдеров тела хозяина node в осях тела в pose;
    // withDescendants - с коллайдерами потомков (у хозяина RigidBody).
    CollectedShapes collectShapes(
        const Node3D& node,
        NodeId owner,
        const Pose& pose,
        JPH::EMotionType motion,
        bool withDescendants
    );
    // Тело Jolt из фигур collected в body.remembered с движением body.motion;
    // false - миру не хватило места.
    bool addSolid(
        const Node& node,
        NodeId owner,
        const RigidBody* rigidBody,
        JPH::EAllowedDOFs allowed,
        bool asleep,
        CollectedShapes& collected,
        const MeshShapeSource& meshes,
        Body& body
    );
    // Датчики тела - туда, где их коллайдеры при положении тела pose.
    void placeSensors(const Body& body, const Pose& pose);
    void markMovedStatic(Body& body);
    void addSensor(
        const Node& node,
        NodeId owner,
        const Pose& pose,
        PendingSensor& trigger,
        const MeshShapeSource& meshes,
        Body& body
    );
    void remove(NodeId owner);
    void destroy(const Body& body);
    void notifyBodyRemoved(JPH::BodyID id);
    void destroyJoltBody(JPH::BodyID id);
    // Узел, телу которого принадлежит коллайдер на node.
    NodeId ownerOf(const Node& node) const;
    // Ревизии трансформов от узлов дочерних коллайдеров до хозяина.
    std::vector<std::uint64_t> childRevisionsOf(const Node& owner) const;
    // Пишет положение тела в узел и запоминает, что в узле получилось.
    void writePose(Node& node, Body& body, const Pose& pose);
    void sortByDepth();

    Scene& m_scene;
    JPH::BodyInterface& m_interface;
    MeshShapeCache& m_meshShapes;
    PhysicsMaterialCache& m_materials;
    ResourceCache& m_resources;
    // Материал по умолчанию, с которым построены тела.
    ResourceId m_defaultMaterial = 0;
    WarnOnce m_warnings;
    std::unordered_map<NodeId, Body> m_bodies;
    // Хозяева тел в порядке глубины узлов.
    std::vector<NodeId> m_order;
    // Коллайдер - узел-хозяин его тела.
    std::unordered_map<ComponentId, NodeId> m_colliderOwners;
    std::unordered_map<std::uint32_t, JoltBodyOwner> m_byJoltId;
    // Коллайдер - тело Jolt, в форме которого он сейчас.
    std::unordered_map<ComponentId, JPH::BodyID> m_colliderBodies;
    // Звено цепи (узел цепи, номер) - его тело Jolt.
    std::map<std::pair<NodeId, int>, JPH::BodyID> m_chainLinks;
    // Номера экземпляров по частям форм тел растительности.
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> m_foliageInstances;
    std::vector<std::pair<int, std::function<void(JPH::BodyID)>>> m_bodyRemoved;
    int m_nextBodyRemovedListener = 0;
    std::vector<NodeId> m_dirtyBranches;
    std::unordered_set<NodeId> m_dirtyOwners;
    std::uint64_t m_staticRevision = 0;
};

} // namespace yqlora
