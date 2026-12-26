#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

class NavigationRegion3D;

// Насколько далеко от карты ещё ищется ближайшая точка по умолчанию, м.
inline constexpr float kDefaultNavigationSearchDistance = 2.0f;

// Карты навигации сцены и запросы к ним: путь, ближайшая точка карты, луч по
// карте. Карты - запечённые карты активных областей (NavigationRegion3D);
// запрос идёт по той карте, на которой есть обе его точки.
class YQLORA_API NavigationWorld final : public SceneSystem {
public:
    YQLORA_TYPE(NavigationWorld, SceneSystem)

    explicit NavigationWorld(Scene& scene);
    ~NavigationWorld() override;

    // Углы пути по карте от from до to, обе точки - на карте (ближайшие к
    // данным); пусто - пути нет или карты нет.
    std::vector<Vec3> findPath(const Vec3& from, const Vec3& to);
    // Ближайшая к point точка карты не дальше maxDistance по каждой оси.
    std::optional<Vec3> nearestPoint(const Vec3& point, float maxDistance = kDefaultNavigationSearchDistance);
    // Луч по карте от from к to: nullopt - дошёл (или карты нет); иначе
    // точка, где упёрся в край карты.
    std::optional<Vec3> raycast(const Vec3& from, const Vec3& to);

    void add(NavigationRegion3D& region);
    void remove(NavigationRegion3D& region);

private:
    struct Map;

    // Карта области, собранная из её данных; nullptr - карты нет.
    Map* mapOf(const NavigationRegion3D& region);
    // Карта, у которой есть точка рядом с каждой из points.
    Map* mapFor(std::initializer_list<Vec3> points, float maxDistance);
    void warnNoMap();

    std::vector<NodeId> m_regions;
    std::map<NodeId, std::unique_ptr<Map>> m_maps;
    bool m_warned = false;
};

} // namespace yqlora
