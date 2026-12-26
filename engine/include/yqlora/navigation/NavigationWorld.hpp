#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {

class NavigationAgent;
class NavigationObstacle;
class NavigationRegion3D;
struct NavigationAreaCost;

// Насколько далеко от карты ещё ищется ближайшая точка по умолчанию, м.
inline constexpr float kDefaultNavigationSearchDistance = 2.0f;

// Карты навигации сцены и запросы к ним: путь, ближайшая точка карты, луч по
// карте. Карты - запечённые карты активных областей (NavigationRegion3D);
// запрос идёт по той карте, на которой есть обе его точки. Агентов
// (NavigationAgent) ведёт толпа Detour их карты, шаг - в update.
class YQLORA_API NavigationWorld final : public SceneSystem {
public:
    YQLORA_TYPE(NavigationWorld, SceneSystem)

    explicit NavigationWorld(Scene& scene);
    ~NavigationWorld() override;

    // Углы пути по карте от from до to, обе точки - на карте (ближайшие к
    // данным); пусто - пути нет или карты нет.
    std::vector<Vec3> findPath(const Vec3& from, const Vec3& to);
    // То же с ценами областей costs поверх цен из настроек проекта (агент).
    std::vector<Vec3> findPath(const Vec3& from, const Vec3& to, std::span<const NavigationAreaCost> costs);
    // Ближайшая к point точка карты не дальше maxDistance по каждой оси.
    std::optional<Vec3> nearestPoint(const Vec3& point, float maxDistance = kDefaultNavigationSearchDistance);
    // Луч по карте от from к to: nullopt - дошёл (или карты нет); иначе
    // точка, где упёрся в край карты.
    std::optional<Vec3> raycast(const Vec3& from, const Vec3& to);

    void add(NavigationRegion3D& region);
    void remove(NavigationRegion3D& region);

    void add(NavigationAgent& agent);
    void remove(NavigationAgent& agent);
    void add(NavigationObstacle& obstacle);
    void remove(NavigationObstacle& obstacle);
    bool setDestination(NavigationAgent& agent, const Vec3& destination);
    void stop(NavigationAgent& agent);

    void update(float deltaSeconds) override;
    void drawDebug(DebugLines& lines, const DebugChannels& channels) override;
    void addDebugChannels(DebugChannels& channels) const override;

private:
    struct Map;
    // Проход агента по связи: от start к end за duration секунд; агент на
    // это время вне толпы.
    struct Crossing {
        bool active = false;
        Vec3 start{0.0f};
        Vec3 end{0.0f};
        float time = 0.0f;
        float duration = 0.0f;
        bool jump = false;
        float jumpHeight = 0.0f;
    };

    // Агент в толпе карты: какой карты и под каким номером; -1 - ещё не в
    // толпе (или проходит связь).
    struct Slot {
        Map* map = nullptr;
        int index = -1;
        Crossing crossing;
    };

    // Ставит агента в толпу карты под ним (снова, если карта перестроена).
    Slot& placed(NavigationAgent& agent);
    void requestTarget(NavigationAgent& agent, Slot& slot);
    // Номер фильтра толпы карты с ценами областей агента.
    static int filterOf(Map& map, const NavigationAgent& agent);
    // Шаг агента после шага толпы: движение узла, поворот, события.
    void move(NavigationAgent& agent, const Slot& slot, float deltaSeconds);
    // Следующий угол пути - связь, и агент у её начала: выйти из толпы и
    // пойти по ней. false - связи нет или далеко.
    bool startCrossing(NavigationAgent& agent, Slot& slot);
    void cross(NavigationAgent& agent, Slot& slot, float deltaSeconds);
    // Дыры препятствий в каждой карте: новые и сдвинутые - заново, и кэш
    // тайлов перестраивает затронутые тайлы.
    void updateObstacles(float deltaSeconds);

    // Карта области, собранная из её данных; nullptr - карты нет.
    Map* mapOf(const NavigationRegion3D& region);
    // Карта, у которой есть точка рядом с каждой из points.
    Map* mapFor(std::initializer_list<Vec3> points, float maxDistance);
    void warnNoMap();

    std::vector<NodeId> m_regions;
    std::map<NodeId, std::unique_ptr<Map>> m_maps;
    std::map<NavigationAgent*, Slot> m_agents;
    std::vector<NavigationObstacle*> m_obstacles;
    bool m_warned = false;
};

} // namespace yqlora
