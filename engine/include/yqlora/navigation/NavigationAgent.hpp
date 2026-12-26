#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/navigation/NavigationRegion3D.hpp"
#include "yqlora/navigation/NavigationSettings.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <string>
#include <vector>

namespace yqlora {

// Своя цена области у агента (вместо цены из настроек проекта) или запрет
// по ней ходить.
struct NavigationAreaCost {
    std::string area;
    float cost = 1.0f;
    bool walkable = true;

    bool operator==(const NavigationAreaCost&) const = default;
};

// Агент по умолчанию - человек: идёт 3.5 м/с, разгоняется за полсекунды,
// разворачивается за четверть секунды, размером с агента карты по умолчанию.
inline constexpr float kDefaultAgentSpeed = 3.5f;
inline constexpr float kDefaultAgentAcceleration = 8.0f;
inline constexpr float kDefaultAgentTurnSpeed = 720.0f;
// Ближе этого к цели (по горизонтали) агент дошёл, м.
inline constexpr float kDefaultAgentStoppingDistance = 0.2f;
// Агент, который столько секунд не сдвинулся на stuckDistance к цели,
// застрял.
inline constexpr float kDefaultAgentStuckSeconds = 1.5f;
inline constexpr float kDefaultAgentStuckDistance = 0.1f;

// Ходит по карте навигации к destination, обходя других агентов (DetourCrowd).
// С CharacterController на узле отдаёт ему желаемую скорость: гравитация,
// ступеньки и столкновения - у физики; без него ведёт узел сам по высоте
// карты. Поворачивает узел по движению (faceMovement). Путь пересчитывается
// сам, когда цель или карта меняются.
class YQLORA_API NavigationAgent final : public Component {
public:
    YQLORA_TYPE(NavigationAgent, Component)

    float speed = kDefaultAgentSpeed;
    float acceleration = kDefaultAgentAcceleration;
    // Градусы в секунду.
    float turnSpeed = kDefaultAgentTurnSpeed;
    bool faceMovement = true;
    // Для обхода других агентов.
    float radius = kDefaultNavigationAgentRadius;
    float height = kDefaultNavigationAgentHeight;
    float stoppingDistance = kDefaultAgentStoppingDistance;
    // Цены областей у этого агента; области без записи - по настройкам.
    std::vector<NavigationAreaCost> areaCosts;

    // Идти к точке. false - пути туда нет (и onNoPath).
    bool setDestination(const Vec3& destination);
    // Остановиться: цель забывается.
    void stop();

    // Цель есть, агент ещё не дошёл.
    bool isMoving() const
    {
        return m_moving;
    }

    const Vec3& destination() const
    {
        return m_destination;
    }

    // Застрял: у агента есть цель, но он уже несколько секунд стоит на месте.
    // В этот момент приходит и onStuck.
    bool isStuck() const
    {
        return m_stuck;
    }

    // Углы пути от агента до цели; пусто - цели нет.
    std::vector<Vec3> path() const;
    // Длина пути до цели по его углам; 0 - цели нет.
    float remainingDistance() const;

    Event<> onArrived;
    Event<> onNoPath;
    Event<> onStuck;

protected:
    void onEnable() override;
    void onDisable() override;

private:
    friend class NavigationWorld;

    Vec3 m_destination{0.0f};
    bool m_moving = false;
    // Скорость падения (с CharacterController, пока он не на земле), м/с.
    float m_fall = 0.0f;
    // Застревание: сколько секунд и откуда агент почти не сдвинулся.
    float m_stillSeconds = 0.0f;
    Vec3 m_stillFrom{0.0f};
    bool m_stuck = false;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::NavigationAreaCost,
    field("area", &yqlora::NavigationAreaCost::area, yqlora::PropertyHint::NavigationAreaName),
    field("cost", &yqlora::NavigationAreaCost::cost).min(yqlora::kMinNavigationAreaCost),
    field("walkable", &yqlora::NavigationAreaCost::walkable)
)
