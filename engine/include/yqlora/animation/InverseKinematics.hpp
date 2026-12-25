#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <map>
#include <vector>

namespace yqlora {

class Node3D;

inline constexpr float kDefaultLookAtLimit = 70.0f;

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

    void solve(TwoBoneIK& limb);
    void solve(
        const std::vector<NodeRef>& bones,
        Node3D& pointer,
        const Vec3& forward,
        const NodeRef& target,
        float maxAngle,
        float weight
    );

    std::map<NodeId, Written> m_written;
};

} // namespace yqlora
