#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <map>
#include <optional>
#include <vector>

namespace yqlora {

class Node3D;

inline constexpr float kDefaultLookAtLimit = 70.0f;
inline constexpr float kNoBendLimit = 180.0f;
inline constexpr int kDefaultChainIterations = 10;
inline constexpr float kDefaultFootRayHeight = 0.5f;
inline constexpr float kDefaultFootMaxDrop = 0.5f;
inline constexpr float kDefaultFootSmoothing = 12.0f;
// Насколько вперёд проносимая нога заглядывает за ступенькой, м.
inline constexpr float kDefaultFootLookAhead = 0.5f;

// Решатели IK - компоненты на узлах скелета. Работают после анимации и до
// отрисовки (IkSystem в systems.update, после AnimationSystem), каждый со
// своим весом weight: 0 - поза анимации как есть, 1 - решение целиком.
// Перед решением кости возвращаются к позе, которую им дал не IK (анимация,
// скрипт, сцена), поэтому решение не копится от кадра к кадру и с весом
// меньше 1 стоит на месте.

// Конечность из двух костей: конец (кисть, стопа) тянется к target, локоть
// или колено гнётся в сторону pole (без него - в ту сторону, куда согнут
// сейчас). Цель дальше длины конечности - конечность вытягивается к ней
// прямо. alignEnd - конец ещё и поворачивается как цель (рука на ручке двери).
class YQLORA_API TwoBoneIK final : public Component {
public:
    YQLORA_TYPE(TwoBoneIK, Component)

    // Конец конечности; его родитель - средний сустав, родитель того - корень.
    NodeRef end;
    NodeRef target;
    NodeRef pole;
    bool alignEnd = false;
    float weight = 1.0f;
};

// Голова и шея поворачиваются к target: ось forward кости-конца (последней в
// bones, в её пространстве) смотрит на цель. Поворот делится между костями
// bones поровну (спина, шея, голова), не больше maxAngle градусов от позы
// анимации: дальше голова остаётся на пределе.
class YQLORA_API LookAtIK final : public Component {
public:
    YQLORA_TYPE(LookAtIK, Component)

    // От корня к голове.
    std::vector<NodeRef> bones;
    NodeRef target;
    Vec3 forward{0.0f, 0.0f, -1.0f};
    float maxAngle = kDefaultLookAtLimit;
    float weight = 1.0f;
};

// Прицел: кости bones (плечо, предплечье, кисть) поворачиваются так, чтобы
// вперёд (-Z) узла pointer (ствол, его дуло) смотрело на target. Как
// LookAtIK, только смотрит не кость, а то, что она держит.
class YQLORA_API AimIK final : public Component {
public:
    YQLORA_TYPE(AimIK, Component)

    std::vector<NodeRef> bones;
    NodeRef pointer;
    NodeRef target;
    float maxAngle = 180.0f;
    float weight = 1.0f;
};

// Цепочка костей любой длины (хвост, щупальце, кабель, шея змеи): конец
// цепочки - последняя кость в bones - тянется к target методом FABRIK, длины
// звеньев прежние, угол между соседними звеньями - не больше maxBend
// градусов. iterations - сколько проходов туда и обратно в кадр.
class YQLORA_API ChainIK final : public Component {
public:
    YQLORA_TYPE(ChainIK, Component)

    // От корня к концу.
    std::vector<NodeRef> bones;
    NodeRef target;
    float maxBend = kNoBendLimit;
    int iterations = kDefaultChainIterations;
    float weight = 1.0f;
};

// Ноги по земле: на узле персонажа (с CharacterController). Из каждой
// стопы - луч вниз сквозь мир физики (слои layers, без самого персонажа):
// стопа встаёт на землю под ней, таз (hips) опускается, чтобы дотянулась
// нижняя нога, стопа поворачивается по наклону земли (alignToSlope). Всё
// сглаживается со скоростью smoothing (в секунду), поэтому на лестнице
// ступни не дрожат. rayHeight - откуда над стопой начинается луч (выше
// ступенька не найдётся), maxDrop - насколько ниже стопа может уйти.
// Ноги - цепочки из двух костей: бедро, голень, стопа, колено сгибается вперёд
// (туда, куда смотрит узел персонажа). В воздухе
// (CharacterController не на земле) ноги плавно возвращаются к анимации.
class YQLORA_API FootIK final : public Component {
public:
    YQLORA_TYPE(FootIK, Component)

    NodeRef leftFoot;
    NodeRef rightFoot;
    NodeRef hips;
    int layers = static_cast<int>(kAllLayers);
    float rayHeight = kDefaultFootRayHeight;
    float maxDrop = kDefaultFootMaxDrop;
    float smoothing = kDefaultFootSmoothing;
    // Нога, которая проносится вперёд, берёт землю и на столько впереди,
    // если там выше: колено поднимается до ступеньки, стопа не волочится по
    // её краю. 0 - только под стопой.
    float lookAhead = kDefaultFootLookAhead;
    bool alignToSlope = true;
    float weight = 1.0f;

    // Сглаженное состояние решателя: подъём земли под стопами, сдвиг таза и
    // наклоны стоп. Не сохраняется.
    struct Feet {
        float left = 0.0f;
        float right = 0.0f;
        float hips = 0.0f;
        Quat leftTilt{1.0f, 0.0f, 0.0f, 0.0f};
        Quat rightTilt{1.0f, 0.0f, 0.0f, 0.0f};
        // Где стопы были в прошлый кадр в осях персонажа: по ним видно,
        // какая нога проносится вперёд.
        Vec3 leftLast{0.0f};
        Vec3 rightLast{0.0f};
        bool hasLast = false;
        // Опорная стопа заперта на точке земли, куда встала, в осях узла, на
        // который встала (plantedOn; 0 - в мире): тело на лестнице едет
        // вверх, а стоящая нога за ним не тянется, на подъёмнике же она едет
        // вместе с полом.
        bool leftPlanted = false;
        bool rightPlanted = false;
        NodeId leftPlantedOn = 0;
        NodeId rightPlantedOn = 0;
        Vec3 leftPlantedAt{0.0f};
        Vec3 rightPlantedAt{0.0f};
        // Секунды без земли: дольше kGroundGrace - ноги отпускаются к анимации.
        float airTime = 0.0f;
    };
    Feet feet;
};

// Положения точек цепочки (корень первый), конец которой тянется к target
// (FABRIK): длины звеньев прежние, угол между соседними звеньями - не
// больше maxBend градусов, корень на месте. iterations проходов или до
// совпадения конца с целью.
YQLORA_API std::vector<Vec3> solveChain(std::vector<Vec3> points, const Vec3& target, float maxBend, int iterations);

// Положения среднего и конечного суставов конечности root - mid - end,
// которой конец тянется к target, длины костей прежние: сгиб в плоскости
// root, target и pole, в сторону pole. Цель дальше длины - конечность прямая
// к ней, ближе разницы длин - на этой разнице.
struct TwoBoneSolution {
    Vec3 mid{0.0f};
    Vec3 end{0.0f};
};

YQLORA_API TwoBoneSolution
solveTwoBone(const Vec3& root, const Vec3& mid, const Vec3& end, const Vec3& target, const Vec3& pole);

// Решает IK сцены после анимации.
class YQLORA_API IkSystem final : public SceneSystem {
public:
    YQLORA_TYPE(IkSystem, SceneSystem)

    using SceneSystem::SceneSystem;

    void update(float deltaSeconds) override;

private:
    // Поворот кости до IK и записанный IK: если с прошлого кадра его никто
    // не менял, он возвращается к позе до IK.
    struct Written {
        Quat before{1.0f, 0.0f, 0.0f, 0.0f};
        Quat after{1.0f, 0.0f, 0.0f, 0.0f};
    };

    // Возвращает кость к позе до IK, если её поворот - прошлое решение.
    void restore(Node3D& bone);
    // Новый поворот кости из решения: с весом weight от позы до IK.
    void write(Node3D& bone, const Quat& solved, float weight);

    // Позиция узла до IK и записанная IK (таз FootIK), как повороты костей.
    struct Placed {
        Vec3 before{0.0f};
        Vec3 after{0.0f};
    };

    void restorePosition(Node3D& node);
    void writePosition(Node3D& node, const Vec3& position);

    // Конечность к target: корень - родитель родителя end; pole - куда
    // сгиб (nullopt - как сейчас); alignTo - мировой поворот конца.
    void reach(
        Node3D& end,
        const Vec3& target,
        const std::optional<Vec3>& pole,
        const std::optional<Quat>& alignTo,
        float weight
    );

    void solve(TwoBoneIK& limb);
    void solve(ChainIK& chain);
    void solve(FootIK& feet, float deltaSeconds);
    void solve(
        const std::vector<NodeRef>& bones,
        Node3D& pointer,
        const Vec3& forward,
        const NodeRef& target,
        float maxAngle,
        float weight
    );

    std::map<NodeId, Written> m_written;
    std::map<NodeId, Placed> m_placed;
};

} // namespace yqlora
