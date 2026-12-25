#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/physics/Collision.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <cstdint>
#include <vector>

namespace yqlora {

class Node3D;
class ResourceCache;

inline constexpr float kDefaultRagdollMass = 70.0f;
inline constexpr float kDefaultRagdollSwing = 45.0f;
inline constexpr float kDefaultRagdollTwist = 20.0f;
inline constexpr float kMinRagdollSize = 0.01f;
inline constexpr float kMaxRagdollAngle = 180.0f;

// Как рэгдолл связан с анимацией.
// Animated: тела кинематические и идут за позой анимации, кости - как в
// анимации; тела толкают другие, в них попадают лучи (попадание в руку).
// Powered: корень (таз) идёт за анимацией, остальные тела - динамические,
// мышцы тянут их к позе анимации; кости - за телами. Удар сдвигает часть,
// и она возвращается.
// Limp: все тела динамические без мышц, кости - за телами: тело падает.
enum class RagdollMode : std::uint8_t {
    Animated,
    Powered,
    Limp,
};

enum class RagdollShape : std::uint8_t {
    Capsule,
    Box,
    Sphere,
};

// Тело одной кости. Форма - в осях кости: центр center, поворот rotation
// (градусы), размер size: у коробки - стороны, у капсулы x - диаметр, y -
// длина целиком вдоль её оси Y, у шара x - диаметр. С родителем (ближайшей
// костью выше с частью) тело скреплено в начале своей кости: конус качания
// swing градусов вокруг оси Y формы и кручение twist в обе стороны.
struct RagdollPart {
    NodeRef bone;
    RagdollShape shape = RagdollShape::Capsule;
    Vec3 center{0.0f};
    Vec3 rotation{0.0f};
    Vec3 size{0.1f, 0.3f, 0.1f};
    float mass = 5.0f;
    float swing = kDefaultRagdollSwing;
    float twist = kDefaultRagdollTwist;

    bool operator==(const RagdollPart&) const = default;
};

// Тела на кости скелета, скреплённые пределами, на узле модели (корне
// скелета). Пределы скреплений отсчитываются от позы костей, в которой
// рэгдолл строится (входит в сцену): обычно это поза привязки модели.
// Части - parts, по порядку от корня к концам (родитель раньше детей);
// ragdollParts строит их по мешу со скином. Устройство -
// docs/architecture/animation.md, раздел "Рэгдоллы".
class YQLORA_API Ragdoll final : public Component {
public:
    YQLORA_TYPE(Ragdoll, Component)

    const std::vector<RagdollPart>& parts() const
    {
        return m_parts;
    }

    void setParts(std::vector<RagdollPart> parts);

    RagdollMode mode() const
    {
        return m_mode;
    }

    // Смена режима сохраняет скорости тел: из Animated в Limp тело падает
    // с той скоростью, с какой его несла анимация.
    void setMode(RagdollMode mode);

    // Мышцы в режиме Powered, как у PhysicsChain: жёсткость, Н*м на радиан,
    // затухание, Н*м*с на радиан, предельный момент, Н*м.
    float stiffness() const
    {
        return m_stiffness;
    }

    void setStiffness(float stiffness);

    float damping() const
    {
        return m_damping;
    }

    void setDamping(float damping);

    float maxTorque() const
    {
        return m_maxTorque;
    }

    void setMaxTorque(float torque);

    // Трение и упругость тел; пусто - материал по умолчанию из настроек проекта.
    Ref<PhysicsMaterialData> material() const
    {
        return m_material;
    }

    void setMaterial(Ref<PhysicsMaterialData> material);

    // Номер части кости bone; -1 - у кости части нет.
    int partOf(const NodeRef& bone) const;

    // Толчок части index в точке point мира, Н*с (попадание пули: номер
    // части - RaycastHit::link). Тело в Animated толчок не сдвигает.
    void addImpulse(int index, const Vec3& impulse, const Vec3& point);
    // Центр тела части в мире и его скорость; без тел или вне частей - 0.
    Vec3 partPosition(int index) const;
    Vec3 partVelocity(int index) const;

    // Тело части коснулось коллайдера другого тела, касается, перестало:
    // номер части - Collision::link.
    Event<Collision> onCollisionEnter;
    Event<Collision> onCollisionStay;
    Event<Collision> onCollisionExit;

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    // Тела нужно построить заново.
    void changed();
    // Режим или мышцы: применяются к готовым телам.
    void tuned();

    std::vector<RagdollPart> m_parts;
    RagdollMode m_mode = RagdollMode::Animated;
    float m_stiffness = 400.0f;
    float m_damping = 20.0f;
    float m_maxTorque = 300.0f;
    Ref<PhysicsMaterialData> m_material;
};

// Части рэгдолла для скелета под узлом root: по мешу со скином (MeshSkin)
// в ветке - каждой кости, к которой вершины привязаны сильнее всего,
// форма по этим вершинам в осях кости: капсула вдоль самой длинной
// стороны, если она заметно длиннее других, иначе коробка. Масса mass
// делится по объёмам. Кости без своих вершин частей не получают. Пусто -
// меша со скином в ветке нет.
YQLORA_API std::vector<RagdollPart> ragdollParts(const Node3D& root, ResourceCache& resources, float mass);

// Кости рэгдоллов идут за телами: после анимации и IK, до отрисовки. Позу
// анимации, к которой тянутся тела, система берёт здесь же, до записи.
class YQLORA_API RagdollSystem final : public SceneSystem {
public:
    YQLORA_TYPE(RagdollSystem, SceneSystem)

    using SceneSystem::SceneSystem;

    void update(float deltaSeconds) override;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::RagdollMode, "Animated", "Powered", "Limp")
YQLORA_ENUM_NAMES(yqlora::RagdollShape, "Capsule", "Box", "Sphere")

YQLORA_RECORD(
    yqlora::RagdollPart,
    field("bone", &yqlora::RagdollPart::bone),
    field("shape", &yqlora::RagdollPart::shape),
    field("center", &yqlora::RagdollPart::center),
    field("rotation", &yqlora::RagdollPart::rotation, yqlora::PropertyHint::Angle),
    field("size", &yqlora::RagdollPart::size),
    field("mass", &yqlora::RagdollPart::mass).min(yqlora::kMinRagdollSize),
    field("swing", &yqlora::RagdollPart::swing, yqlora::PropertyHint::Angle).range(0.0f, yqlora::kMaxRagdollAngle),
    field("twist", &yqlora::RagdollPart::twist, yqlora::PropertyHint::Angle).range(0.0f, yqlora::kMaxRagdollAngle)
)
