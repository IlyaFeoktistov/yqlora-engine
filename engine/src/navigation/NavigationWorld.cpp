#include "yqlora/navigation/NavigationWorld.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/navigation/NavigationAgent.hpp"
#include "yqlora/navigation/NavigationDebug.hpp"
#include "yqlora/navigation/NavigationMeshData.hpp"
#include "yqlora/navigation/NavigationObstacle.hpp"
#include "yqlora/navigation/NavigationRegion3D.hpp"
#include "yqlora/navigation/NavigationSettings.hpp"
#include "yqlora/navigation/NavigationTileCache.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <DetourAlloc.h>
#include <DetourCommon.h>
#include <DetourCrowd.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstring>

namespace yqlora {

namespace {

// Узлов поиска пути: хватает карте в сотни тайлов.
constexpr int kSearchNodes = 2048;
// Многоугольников в пути и углов в его прямой версии.
constexpr int kMaxPathPolygons = 256;
constexpr int kMaxPathPoints = 256;
// Агентов в толпе одной карты.
constexpr int kMaxCrowdAgents = 256;
// Толпа видит соседей в стольких радиусах агента и сглаживает путь на
// стольких.
constexpr float kCollisionRangeRadii = 12.0f;
constexpr float kPathOptimizationRadii = 30.0f;
// Насколько агенты держатся друг от друга при обходе.
constexpr float kSeparationWeight = 2.0f;
// Самый большой радиус агента, которого толпа примет, м.
constexpr float kMaxCrowdAgentRadius = 2.0f;
// Узел дальше этого от своего места в толпе - толпа переносит агента к узлу.
constexpr float kResyncDistance = 0.01f;
// Агент ближе стольких своих радиусов к началу связи начинает её проходить
// (толпа Detour начала бы свой проход с 2.25 радиуса).
constexpr float kLinkTriggerRadii = 2.5f;
// Самый короткий проход связи, с: короче - рывок.
constexpr float kMinCrossingSeconds = 0.2f;

std::array<float, 3> toDetour(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

Vec3 fromDetour(const float* v)
{
    return {v[0], v[1], v[2]};
}

// Фильтр запросов: цены областей из настроек, поверх - свои цены агента;
// область, по которой агенту нельзя, исключается своим битом флагов.
void fillFilter(dtQueryFilter& filter, const NavigationSettings& settings, std::span<const NavigationAreaCost> costs)
{
    const std::vector<NavigationArea>& areas = settings.areas();
    unsigned short include = 0;
    for (std::size_t i = 0; i < areas.size(); ++i) {
        filter.setAreaCost(static_cast<int>(i), areas[i].cost);
        include |= static_cast<unsigned short>(1u << i);
    }
    for (const NavigationAreaCost& cost : costs) {
        const int index = settings.areaIndex(cost.area);
        if (index < 0) {
            continue;
        }
        filter.setAreaCost(index, std::max(cost.cost, kMinNavigationAreaCost));
        if (!cost.walkable) {
            include &= static_cast<unsigned short>(~(1u << index));
        }
    }
    filter.setIncludeFlags(include);
    filter.setExcludeFlags(0);
}

// Препятствий на карте одновременно.
constexpr int kMaxObstacles = 256;
// Препятствие, сдвинутое меньше этого (м и градусы), дыру не переносит.
constexpr float kObstacleMoveTolerance = 0.05f;
constexpr float kObstacleTurnTolerance = 2.0f;

// Доводит тайл, который DetourTileCache собрал из слоя: области Detour - номер
// области раздела Navigation (в слое он записан плюс один), флаг - бит
// области; связи карты добавляются в тайл (Detour берёт начинающиеся в нём).
class LinkMeshProcess final : public dtTileCacheMeshProcess {
public:
    void setLinks(const std::vector<NavigationLinkData>& links)
    {
        m_vertices.clear();
        m_radii.clear();
        m_flags.clear();
        m_areas.clear();
        m_directions.clear();
        m_ids.clear();
        for (std::size_t i = 0; i < links.size(); ++i) {
            const NavigationLinkData& link = links[i];
            m_vertices.insert(
                m_vertices.end(),
                {link.start.x, link.start.y, link.start.z, link.end.x, link.end.y, link.end.z}
            );
            m_radii.push_back(link.radius);
            m_flags.push_back(static_cast<unsigned short>(1u << link.area));
            m_areas.push_back(link.area);
            m_directions.push_back(link.bidirectional ? DT_OFFMESH_CON_BIDIR : 0);
            m_ids.push_back(static_cast<unsigned int>(i));
        }
    }

    void process(dtNavMeshCreateParams* params, unsigned char* polyAreas, unsigned short* polyFlags) override
    {
        for (int i = 0; i < params->polyCount; ++i) {
            polyAreas[i] = polyAreas[i] > 0 ? static_cast<unsigned char>(polyAreas[i] - 1) : 0;
            polyFlags[i] = static_cast<unsigned short>(1u << polyAreas[i]);
        }
        params->offMeshConVerts = m_vertices.data();
        params->offMeshConRad = m_radii.data();
        params->offMeshConFlags = m_flags.data();
        params->offMeshConAreas = m_areas.data();
        params->offMeshConDir = m_directions.data();
        params->offMeshConUserID = m_ids.data();
        params->offMeshConCount = static_cast<int>(m_ids.size());
    }

private:
    std::vector<float> m_vertices;
    std::vector<float> m_radii;
    std::vector<unsigned short> m_flags;
    std::vector<unsigned char> m_areas;
    std::vector<unsigned char> m_directions;
    std::vector<unsigned int> m_ids;
};

} // namespace

struct NavigationWorld::Map {
    Map() = default;
    Map(const Map&) = delete;
    Map& operator=(const Map&) = delete;

    ~Map()
    {
        dtFreeCrowd(crowd);
        dtFreeNavMeshQuery(query);
        dtFreeTileCache(cache);
        dtFreeNavMesh(mesh);
    }

    std::uint64_t revision = 0;
    dtNavMesh* mesh = nullptr;
    dtNavMeshQuery* query = nullptr;
    // Слои карты: из них строятся тайлы, препятствия их перестраивают.
    dtTileCache* cache = nullptr;
    dtTileCacheAlloc allocator;
    NavigationTileCompressor compressor;
    LinkMeshProcess process;
    // Толпа агентов этой карты; создаётся с первым агентом.
    dtCrowd* crowd = nullptr;
    // Цены областей фильтров толпы по номеру: 0 - по настройкам проекта,
    // дальше - свои цены агентов (одинаковые делят фильтр).
    std::vector<std::vector<NavigationAreaCost>> crowdFilters{{}};
    // Связи карты по userId Detour.
    std::vector<NavigationLinkData> links;
    // Радиус агента карты: дыра препятствия шире на него.
    float agentRadius = 0.0f;
    // Дыры препятствий в кэше и каким ящиком каждая вырезана.
    struct Hole {
        dtObstacleRef ref = 0;
        Vec3 center{0.0f};
        Vec3 halfExtents{0.0f};
        float yaw = 0.0f;
    };
    std::map<const NavigationObstacle*, Hole> holes;
    dtQueryFilter filter;

    // Многоугольник карты у point и точка на нём; 0 - рядом карты нет.
    dtPolyRef nearest(const Vec3& point, float maxDistance, Vec3& onMap) const
    {
        const auto center = toDetour(point);
        const std::array<float, 3> extents{maxDistance, maxDistance, maxDistance};
        dtPolyRef polygon = 0;
        std::array<float, 3> nearest{};
        if (dtStatusFailed(query->findNearestPoly(center.data(), extents.data(), &filter, &polygon, nearest.data()))) {
            return 0;
        }
        onMap = fromDetour(nearest.data());

        return polygon;
    }
};

NavigationWorld::NavigationWorld(Scene& scene)
    : SceneSystem(scene)
{
}

NavigationWorld::~NavigationWorld() = default;

void NavigationWorld::add(NavigationRegion3D& region)
{
    if (std::ranges::find(m_regions, region.id()) == m_regions.end()) {
        m_regions.push_back(region.id());
    }
}

void NavigationWorld::remove(NavigationRegion3D& region)
{
    std::erase(m_regions, region.id());
    m_maps.erase(region.id());
}

NavigationWorld::Map* NavigationWorld::mapOf(const NavigationRegion3D& region)
{
    ResourceCache& resources = scene().services().resources();
    const auto loaded = resources.get<NavigationMeshData>(region.map.id);
    auto& map = m_maps[region.id()];
    if (!loaded.data) {
        map.reset();

        return nullptr;
    }
    if (map && map->revision == loaded.revision) {
        fillFilter(map->filter, navigationSettingsOf(scene().services()), {});

        return map.get();
    }
    const NavigationMeshData& data = *loaded.data;
    auto built = std::make_unique<Map>();
    built->revision = loaded.revision;
    built->mesh = dtAllocNavMesh();
    built->query = dtAllocNavMeshQuery();
    built->cache = dtAllocTileCache();
    built->links = data.links;
    built->agentRadius = data.agentRadius;
    built->process.setLinks(built->links);
    const auto origin = toDetour(data.origin);
    const float tileWorld = static_cast<float>(data.tileCells) * data.cellSize;
    dtTileCacheParams cacheParams{};
    std::memcpy(cacheParams.orig, origin.data(), sizeof(cacheParams.orig));
    cacheParams.cs = data.cellSize;
    cacheParams.ch = data.cellHeight;
    cacheParams.width = data.tileCells;
    cacheParams.height = data.tileCells;
    cacheParams.walkableHeight = data.agentHeight;
    cacheParams.walkableRadius = data.agentRadius;
    cacheParams.walkableClimb = data.stepHeight;
    cacheParams.maxSimplificationError = kNavigationMaxContourError;
    cacheParams.maxTiles = std::max(data.maxTiles, 1);
    cacheParams.maxObstacles = kMaxObstacles;
    dtNavMeshParams params{};
    std::memcpy(params.orig, origin.data(), sizeof(params.orig));
    params.tileWidth = tileWorld;
    params.tileHeight = tileWorld;
    params.maxTiles = std::max(data.maxTiles, 1);
    params.maxPolys = std::max(data.maxPolygons, 1);
    if (!built->mesh || !built->query || !built->cache || dtStatusFailed(built->mesh->init(&params))
        || dtStatusFailed(built->cache->init(&cacheParams, &built->allocator, &built->compressor, &built->process))) {
        log::error("Navigation: the map of '{}' cannot be built", region.name());
        map.reset();

        return nullptr;
    }
    for (const NavigationLayerData& layer : data.layers) {
        // Кэш владеет копией слоя и освобождает её сам.
        auto* bytes = static_cast<unsigned char*>(dtAlloc(static_cast<int>(layer.bytes.size()), DT_ALLOC_PERM));
        if (!bytes) {
            continue;
        }
        std::memcpy(bytes, layer.bytes.data(), layer.bytes.size());
        if (dtStatusFailed(
                built->cache->addTile(bytes, static_cast<int>(layer.bytes.size()), DT_COMPRESSEDTILE_FREE_DATA, nullptr)
            )) {
            dtFree(bytes);
        }
    }
    for (const NavigationLayerData& layer : data.layers) {
        // Тайл строится из всех своих слоёв сразу: второй раз - тот же тайл.
        if (layer.layer == 0) {
            built->cache->buildNavMeshTilesAt(layer.x, layer.y, built->mesh);
        }
    }
    if (dtStatusFailed(built->query->init(built->mesh, kSearchNodes))) {
        map.reset();

        return nullptr;
    }
    fillFilter(built->filter, navigationSettingsOf(scene().services()), {});
    map = std::move(built);

    return map.get();
}

NavigationWorld::Map* NavigationWorld::mapFor(std::initializer_list<Vec3> points, float maxDistance)
{
    bool anyMap = false;
    for (const NodeId id : m_regions) {
        const auto* region = scene().find<NavigationRegion3D>(NodeRef{id});
        if (!region || !region->activeInHierarchy()) {
            continue;
        }
        Map* map = mapOf(*region);
        if (!map) {
            continue;
        }
        anyMap = true;
        const bool covers = std::ranges::all_of(points, [&](const Vec3& point) {
            Vec3 onMap(0.0f);
            return map->nearest(point, maxDistance, onMap) != 0;
        });
        if (covers) {
            return map;
        }
    }
    if (!anyMap) {
        warnNoMap();
    }

    return nullptr;
}

void NavigationWorld::warnNoMap()
{
    if (!m_warned) {
        log::warn("Navigation: the scene has no baked navigation map, paths are not found");
        m_warned = true;
    }
}

std::vector<Vec3> NavigationWorld::findPath(const Vec3& from, const Vec3& to)
{
    return findPath(from, to, {});
}

std::vector<Vec3> NavigationWorld::findPath(const Vec3& from, const Vec3& to, std::span<const NavigationAreaCost> costs)
{
    Map* map = mapFor({from, to}, kDefaultNavigationSearchDistance);
    if (!map) {
        return {};
    }
    dtQueryFilter filter;
    fillFilter(filter, navigationSettingsOf(scene().services()), costs);
    Vec3 start(0.0f);
    Vec3 end(0.0f);
    const dtPolyRef startPolygon = map->nearest(from, kDefaultNavigationSearchDistance, start);
    const dtPolyRef endPolygon = map->nearest(to, kDefaultNavigationSearchDistance, end);
    const auto startPoint = toDetour(start);
    auto endPoint = toDetour(end);
    std::array<dtPolyRef, kMaxPathPolygons> corridor{};
    int corridorSize = 0;
    const dtStatus status = map->query->findPath(
        startPolygon,
        endPolygon,
        startPoint.data(),
        endPoint.data(),
        &filter,
        corridor.data(),
        &corridorSize,
        kMaxPathPolygons
    );
    if (dtStatusFailed(status) || corridorSize == 0) {
        return {};
    }
    // Цель недостижима целиком: путь доходит до ближайшего к ней места.
    // Это не путь к цели.
    if (corridor[static_cast<std::size_t>(corridorSize - 1)] != endPolygon) {
        return {};
    }
    std::array<float, kMaxPathPoints * 3> points{};
    int pointCount = 0;
    map->query->findStraightPath(
        startPoint.data(),
        endPoint.data(),
        corridor.data(),
        corridorSize,
        points.data(),
        nullptr,
        nullptr,
        &pointCount,
        kMaxPathPoints
    );
    std::vector<Vec3> path;
    path.reserve(static_cast<std::size_t>(pointCount));
    for (int i = 0; i < pointCount; ++i) {
        path.push_back(fromDetour(&points[static_cast<std::size_t>(i * 3)]));
    }

    return path;
}

std::optional<Vec3> NavigationWorld::nearestPoint(const Vec3& point, float maxDistance)
{
    Map* map = mapFor({point}, maxDistance);
    if (!map) {
        return std::nullopt;
    }
    Vec3 onMap(0.0f);
    if (map->nearest(point, maxDistance, onMap) == 0) {
        return std::nullopt;
    }

    return onMap;
}

std::optional<Vec3> NavigationWorld::raycast(const Vec3& from, const Vec3& to)
{
    Map* map = mapFor({from}, kDefaultNavigationSearchDistance);
    if (!map) {
        return std::nullopt;
    }
    Vec3 start(0.0f);
    const dtPolyRef startPolygon = map->nearest(from, kDefaultNavigationSearchDistance, start);
    const auto startPoint = toDetour(start);
    const auto endPoint = toDetour(Vec3(to.x, start.y, to.z));
    float hit = FLT_MAX;
    std::array<float, 3> normal{};
    std::array<dtPolyRef, kMaxPathPolygons> crossed{};
    int crossedCount = 0;
    const dtStatus status = map->query->raycast(
        startPolygon,
        startPoint.data(),
        endPoint.data(),
        &map->filter,
        &hit,
        normal.data(),
        crossed.data(),
        &crossedCount,
        kMaxPathPolygons
    );
    // FLT_MAX - луч дошёл до конца, не встретив края карты.
    if (dtStatusFailed(status) || hit == FLT_MAX) {
        return std::nullopt;
    }
    const Vec3 end(to.x, start.y, to.z);

    return start + (end - start) * hit;
}

namespace {

Vec3 nodePosition(const NavigationAgent& agent)
{
    const auto* node = dynamic_cast<const Node3D*>(agent.owner());

    return node ? node->worldPosition() : Vec3(0.0f);
}

dtCrowdAgentParams crowdParams(const NavigationAgent& agent, int filter)
{
    dtCrowdAgentParams params{};
    params.queryFilterType = static_cast<unsigned char>(filter);
    params.radius = std::min(agent.radius, kMaxCrowdAgentRadius);
    params.height = agent.height;
    params.maxAcceleration = agent.acceleration;
    params.maxSpeed = agent.speed;
    params.collisionQueryRange = params.radius * kCollisionRangeRadii;
    params.pathOptimizationRange = params.radius * kPathOptimizationRadii;
    // Без DT_CROWD_OPTIMIZE_VIS: она срезает путь напрямик по лучу, а луч
    // цен областей не знает - агент шёл бы прямо через болото.
    params.updateFlags = DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_TOPO | DT_CROWD_OBSTACLE_AVOIDANCE
                         | DT_CROWD_SEPARATION;
    params.separationWeight = kSeparationWeight;

    return params;
}

float horizontalDistance(const Vec3& a, const Vec3& b)
{
    return glm::length(Vec2(a.x - b.x, a.z - b.z));
}

} // namespace

void NavigationWorld::add(NavigationAgent& agent)
{
    m_agents.try_emplace(&agent);
}

void NavigationWorld::remove(NavigationAgent& agent)
{
    const auto found = m_agents.find(&agent);
    if (found == m_agents.end()) {
        return;
    }
    const Slot& slot = found->second;
    if (slot.map && slot.index >= 0 && slot.map->crowd) {
        slot.map->crowd->removeAgent(slot.index);
    }
    m_agents.erase(found);
}

NavigationWorld::Slot& NavigationWorld::placed(NavigationAgent& agent)
{
    Slot& slot = m_agents[&agent];
    const Vec3 position = nodePosition(agent);
    Map* map = mapFor({position}, kDefaultNavigationSearchDistance);
    // Карта та же, что была: агент на месте (перестроенная карта - другая).
    if (map && map == slot.map && slot.index >= 0) {
        return slot;
    }
    if (slot.map && slot.index >= 0 && slot.map->crowd) {
        slot.map->crowd->removeAgent(slot.index);
    }
    slot = Slot{};
    if (!map) {
        return slot;
    }
    if (!map->crowd) {
        map->crowd = dtAllocCrowd();
        if (!map->crowd || !map->crowd->init(kMaxCrowdAgents, kMaxCrowdAgentRadius, map->mesh)) {
            dtFreeCrowd(map->crowd);
            map->crowd = nullptr;

            return slot;
        }
    }
    Vec3 onMap(0.0f);
    map->nearest(position, kDefaultNavigationSearchDistance, onMap);
    const dtCrowdAgentParams params = crowdParams(agent, 0);
    const int index = map->crowd->addAgent(toDetour(onMap).data(), &params);
    if (index < 0) {
        return slot;
    }
    slot = {.map = map, .index = index, .crossing = {}};
    if (agent.m_moving) {
        requestTarget(agent, slot);
    }

    return slot;
}

int NavigationWorld::filterOf(Map& map, const NavigationAgent& agent)
{
    if (agent.areaCosts.empty()) {
        return 0;
    }
    const auto found = std::ranges::find(map.crowdFilters, agent.areaCosts);
    if (found != map.crowdFilters.end()) {
        return static_cast<int>(found - map.crowdFilters.begin());
    }
    // Фильтров у толпы ограниченно: лишние наборы цен идут по настройкам.
    if (map.crowdFilters.size() >= static_cast<std::size_t>(DT_CROWD_MAX_QUERY_FILTER_TYPE)) {
        return 0;
    }
    map.crowdFilters.push_back(agent.areaCosts);

    return static_cast<int>(map.crowdFilters.size() - 1);
}

void NavigationWorld::requestTarget(NavigationAgent& agent, Slot& slot)
{
    Vec3 target(0.0f);
    const dtPolyRef polygon = slot.map->nearest(agent.m_destination, kDefaultNavigationSearchDistance, target);
    if (polygon != 0) {
        slot.map->crowd->requestMoveTarget(slot.index, polygon, toDetour(target).data());
    }
}

bool NavigationWorld::setDestination(NavigationAgent& agent, const Vec3& destination)
{
    if (findPath(nodePosition(agent), destination, agent.areaCosts).empty()) {
        stop(agent);
        agent.onNoPath.emit();

        return false;
    }
    agent.m_destination = destination;
    agent.m_moving = true;
    agent.m_stuck = false;
    agent.m_stillSeconds = 0.0f;
    agent.m_stillFrom = nodePosition(agent);
    Slot& slot = placed(agent);
    if (slot.map && slot.index >= 0) {
        requestTarget(agent, slot);
    }

    return true;
}

void NavigationWorld::stop(NavigationAgent& agent)
{
    agent.m_moving = false;
    const auto found = m_agents.find(&agent);
    if (found != m_agents.end() && found->second.map && found->second.index >= 0) {
        found->second.map->crowd->resetMoveTarget(found->second.index);
    }
}

void NavigationWorld::update(float deltaSeconds)
{
    if (deltaSeconds <= 0.0f) {
        return;
    }
    updateObstacles(deltaSeconds);
    if (m_agents.empty()) {
        return;
    }
    // Толпа знает, где узлы на самом деле: их двигала физика или код.
    std::vector<dtCrowd*> crowds;
    for (auto& [agent, unused] : m_agents) {
        if (!agent->activeAndEnabled() || m_agents[agent].crossing.active) {
            continue;
        }
        Slot& slot = placed(*agent);
        if (!slot.map || slot.index < 0) {
            continue;
        }
        if (startCrossing(*agent, slot)) {
            continue;
        }
        dtCrowd& crowd = *slot.map->crowd;
        const dtCrowdAgentParams params = crowdParams(*agent, filterOf(*slot.map, *agent));
        crowd.updateAgentParameters(slot.index, &params);
        dtCrowdAgent* member = crowd.getEditableAgent(slot.index);
        const Vec3 position = nodePosition(*agent);
        if (member && glm::length(fromDetour(member->npos) - position) > kResyncDistance) {
            const auto wanted = toDetour(position);
            member->corridor.movePosition(wanted.data(), slot.map->query, &slot.map->filter);
            dtVcopy(member->npos, member->corridor.getPos());
        }
        if (std::ranges::find(crowds, &crowd) == crowds.end()) {
            crowds.push_back(&crowd);
        }
    }
    const NavigationSettings& settings = navigationSettingsOf(scene().services());
    for (auto& [id, map] : m_maps) {
        if (map && map->crowd) {
            for (std::size_t i = 0; i < map->crowdFilters.size(); ++i) {
                fillFilter(*map->crowd->getEditableFilter(static_cast<int>(i)), settings, map->crowdFilters[i]);
            }
        }
    }
    for (dtCrowd* crowd : crowds) {
        crowd->update(deltaSeconds, nullptr);
    }
    for (auto& [agent, slot] : m_agents) {
        if (!agent->activeAndEnabled()) {
            continue;
        }
        if (slot.crossing.active) {
            cross(*agent, slot, deltaSeconds);
        } else if (slot.map && slot.index >= 0) {
            move(*agent, slot, deltaSeconds);
        }
    }
}

bool NavigationWorld::startCrossing(NavigationAgent& agent, Slot& slot)
{
    const dtCrowdAgent* member = slot.map->crowd->getAgent(slot.index);
    if (!agent.m_moving || !member || member->ncorners == 0
        || (member->cornerFlags[0] & DT_STRAIGHTPATH_OFFMESH_CONNECTION) == 0) {
        return false;
    }
    const Vec3 position = nodePosition(agent);
    if (horizontalDistance(position, fromDetour(member->cornerVerts)) > agent.radius * kLinkTriggerRadii) {
        return false;
    }
    const dtOffMeshConnection* connection = slot.map->mesh->getOffMeshConnectionByRef(member->cornerPolys[0]);
    if (!connection || connection->userId >= slot.map->links.size()) {
        return false;
    }
    const NavigationLinkData& link = slot.map->links[connection->userId];
    // Проходится от ближнего к агенту конца к дальнему.
    Vec3 start = fromDetour(connection->pos);
    Vec3 end = fromDetour(connection->pos + 3);
    if (glm::length(position - end) < glm::length(position - start)) {
        std::swap(start, end);
    }
    slot.map->crowd->removeAgent(slot.index);
    slot.index = -1;
    slot.crossing = {
        .active = true,
        .start = position,
        .end = end,
        .time = 0.0f,
        .duration = std::max(glm::length(end - position) / std::max(link.speed, math::kEpsilon), kMinCrossingSeconds),
        .jump = link.kind == NavigationLinkKind::Jump,
        .jumpHeight = link.jumpHeight,
    };

    return true;
}

void NavigationWorld::cross(NavigationAgent& agent, Slot& slot, float deltaSeconds)
{
    auto* node = dynamic_cast<Node3D*>(agent.owner());
    Crossing& crossing = slot.crossing;
    if (!node) {
        crossing.active = false;

        return;
    }
    crossing.time = std::min(crossing.time + deltaSeconds, crossing.duration);
    const float t = crossing.time / crossing.duration;
    Vec3 position = glm::mix(crossing.start, crossing.end, t);
    // Прыжок - парабола, выше прямой на jumpHeight в середине.
    if (crossing.jump) {
        position.y += 4.0f * crossing.jumpHeight * t * (1.0f - t);
    }
    // Узел ставится прямо (CharacterController встанет туда же): связь
    // проходит то, чего физика не пропустила бы.
    node->setWorldPosition(position);
    agent.m_fall = 0.0f;
    agent.m_stillFrom = position;
    agent.m_stillSeconds = 0.0f;
    const Vec3 horizontal(crossing.end.x - crossing.start.x, 0.0f, crossing.end.z - crossing.start.z);
    if (agent.faceMovement && glm::length(horizontal) > math::kEpsilon) {
        const Pose pose = poseOf(node->worldMatrix());
        node->setWorldMatrix(
            worldWithPose(node->worldMatrix(), {pose.position, lookRotationOf(yawDegreesOf(horizontal), 0.0f)})
        );
    }
    if (crossing.time < crossing.duration) {
        return;
    }
    // Прошёл: обратно в толпу (она поставит агента на карту у конца и снова
    // поведёт к цели).
    crossing.active = false;
    slot.map = nullptr;
}

void NavigationWorld::move(NavigationAgent& agent, const Slot& slot, float deltaSeconds)
{
    auto* node = dynamic_cast<Node3D*>(agent.owner());
    const dtCrowdAgent* member = slot.map->crowd->getAgent(slot.index);
    if (!node || !member) {
        return;
    }
    const Vec3 velocity = agent.m_moving ? fromDetour(member->nvel) : Vec3(0.0f);
    if (auto* controller = agent.owner()->getComponent<CharacterController>()) {
        // Вниз ведёт физика: на земле скорость падения сбрасывается.
        const PhysicsWorld* physics = scene().system<PhysicsWorld>();
        const float gravity = physics ? physics->gravity().y : 0.0f;
        agent.m_fall = controller->isGrounded() ? 0.0f : agent.m_fall + gravity * deltaSeconds;
        controller->move({velocity.x, agent.m_fall, velocity.z}, deltaSeconds);
    } else {
        node->setWorldPosition(fromDetour(member->npos));
    }
    const Vec3 horizontal(velocity.x, 0.0f, velocity.z);
    if (agent.faceMovement && glm::length(horizontal) > math::kEpsilon) {
        const Pose pose = poseOf(node->worldMatrix());
        const float yaw = yawDegreesOf(node->worldForward());
        const float limit = agent.turnSpeed * deltaSeconds;
        const float turn = std::clamp(math::wrapDegrees(yawDegreesOf(horizontal) - yaw), -limit, limit);
        node->setWorldMatrix(worldWithPose(node->worldMatrix(), {pose.position, lookRotationOf(yaw + turn, 0.0f)}));
    }
    if (!agent.m_moving) {
        return;
    }
    const Vec3 position = node->worldPosition();
    if (horizontalDistance(position, agent.m_destination) <= agent.stoppingDistance) {
        stop(agent);
        agent.onArrived.emit();

        return;
    }
    // Застрял: долго не сдвигается, хотя идёт.
    if (glm::length(position - agent.m_stillFrom) > kDefaultAgentStuckDistance) {
        agent.m_stillFrom = position;
        agent.m_stillSeconds = 0.0f;
        agent.m_stuck = false;
    } else {
        agent.m_stillSeconds += deltaSeconds;
        if (!agent.m_stuck && agent.m_stillSeconds >= kDefaultAgentStuckSeconds) {
            agent.m_stuck = true;
            agent.onStuck.emit();
        }
    }
}

namespace {

// Карта приподнята над полом, чтобы не тонуть в нём.
constexpr float kDebugLift = 0.05f;
// Внутренние рёбра карты - цветом области, бледнее края.
constexpr float kMapEdgeAlpha = 0.35f;
constexpr DebugPen kAgentPen{.color = {0.3f, 1.0f, 0.4f, 1.0f}};
constexpr DebugPen kPathPen{.color = {1.0f, 0.85f, 0.2f, 1.0f}};
constexpr DebugPen kVelocityPen{.color = {1.0f, 0.4f, 0.2f, 1.0f}};
constexpr DebugPen kObstaclePen{.color = {1.0f, 0.3f, 0.3f, 1.0f}};
constexpr float kDestinationSize = 0.2f;
// Стрела скорости - путь за столько секунд.
constexpr float kVelocityArrowSeconds = 0.5f;

void drawMap(const dtNavMesh& mesh, const NavigationSettings& settings, DebugLines& lines)
{
    const std::vector<NavigationArea>& areas = settings.areas();
    const Vec3 lift(0.0f, kDebugLift, 0.0f);
    for (int i = 0; i < mesh.getMaxTiles(); ++i) {
        const dtMeshTile* tile = mesh.getTile(i);
        if (!tile || !tile->header) {
            continue;
        }
        for (int p = 0; p < tile->header->polyCount; ++p) {
            const dtPoly& polygon = tile->polys[p];
            if (polygon.getType() != DT_POLYTYPE_GROUND) {
                continue;
            }
            const std::size_t area = polygon.getArea();
            const Vec4 color = area < areas.size() ? areas[area].color : kWalkableAreaColor;
            const DebugPen border{.color = color};
            const DebugPen edge{.color = {color.r, color.g, color.b, color.a * kMapEdgeAlpha}};
            for (int v = 0; v < polygon.vertCount; ++v) {
                const int next = (v + 1) % polygon.vertCount;
                const Vec3 a = fromDetour(&tile->verts[polygon.verts[v] * 3]) + lift;
                const Vec3 b = fromDetour(&tile->verts[polygon.verts[next] * 3]) + lift;
                // Без соседа - край карты.
                lines.line(a, b, polygon.neis[v] == 0 ? border : edge);
            }
        }
    }
}

// Отрезков в дуге связи на гизмо.
constexpr int kLinkArcSegments = 12;

// Связи: дуга прыжка или прямая подъёма цветом области, круги поиска карты
// у концов.
void drawLinks(std::span<const NavigationLinkData> links, const NavigationSettings& settings, DebugLines& lines)
{
    const std::vector<NavigationArea>& areas = settings.areas();
    const Quat flat = glm::angleAxis(glm::half_pi<float>(), Vec3(1.0f, 0.0f, 0.0f));
    for (const NavigationLinkData& link : links) {
        const Vec4 color = link.area < areas.size() ? areas[link.area].color : kWalkableAreaColor;
        const DebugPen pen{.color = color};
        const float height = link.kind == NavigationLinkKind::Jump ? link.jumpHeight : 0.0f;
        Vec3 previous = link.start;
        for (int i = 1; i <= kLinkArcSegments; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kLinkArcSegments);
            Vec3 point = glm::mix(link.start, link.end, t);
            point.y += 4.0f * height * t * (1.0f - t);
            lines.line(previous, point, pen);
            previous = point;
        }
        lines.circle(link.start, flat, link.radius, pen);
        lines.circle(link.end, flat, link.radius, pen);
    }
}

} // namespace

void NavigationWorld::drawDebug(DebugLines& lines, const DebugRequest& request)
{
    const DebugChannels& channels = request.channels;
    if (channels.contains(kNavigationMapDebugChannel)) {
        for (const NodeId id : m_regions) {
            const auto* region = scene().find<NavigationRegion3D>(NodeRef{id});
            if (const Map* map = region && region->activeInHierarchy() ? mapOf(*region) : nullptr) {
                const NavigationSettings& settings = navigationSettingsOf(scene().services());
                drawMap(*map->mesh, settings, lines);
                drawLinks(map->links, settings, lines);
                // Дыры препятствий - ящиками, как их вырезали.
                for (const auto& [obstacle, hole] : map->holes) {
                    const Quat turn = glm::angleAxis(glm::radians(-hole.yaw), Vec3(0.0f, 1.0f, 0.0f));
                    lines.box(hole.center, hole.halfExtents, turn, kObstaclePen);
                }
            }
        }
    }
    if (!channels.contains(kNavigationAgentsDebugChannel)) {
        return;
    }
    const Quat flat = glm::angleAxis(glm::half_pi<float>(), Vec3(1.0f, 0.0f, 0.0f));
    for (auto& [agent, slot] : m_agents) {
        const auto* node = dynamic_cast<const Node3D*>(agent->owner());
        if (!node || !agent->activeAndEnabled()) {
            continue;
        }
        const Vec3 position = node->worldPosition();
        lines.circle(position + Vec3(0.0f, kDebugLift, 0.0f), flat, agent->radius, kAgentPen);
        if (agent->isMoving()) {
            const std::vector<Vec3> corners = agent->path();
            for (std::size_t i = 1; i < corners.size(); ++i) {
                lines.line(corners[i - 1], corners[i], kPathPen);
            }
            lines.point(agent->destination(), kDestinationSize, kPathPen);
        }
        if (slot.map && slot.index >= 0) {
            if (const dtCrowdAgent* member = slot.map->crowd->getAgent(slot.index)) {
                lines.arrow(position, position + fromDetour(member->nvel) * kVelocityArrowSeconds, kVelocityPen);
            }
        }
    }
}

void NavigationWorld::addDebugChannels(DebugChannels& channels) const
{
    for (const std::string_view channel : kNavigationDebugChannels) {
        channels.emplace(channel);
    }
}

void NavigationWorld::add(NavigationObstacle& obstacle)
{
    if (std::ranges::find(m_obstacles, &obstacle) == m_obstacles.end()) {
        m_obstacles.push_back(&obstacle);
    }
}

void NavigationWorld::remove(NavigationObstacle& obstacle)
{
    std::erase(m_obstacles, &obstacle);
    for (auto& [id, map] : m_maps) {
        if (!map || !map->cache) {
            continue;
        }
        if (const auto hole = map->holes.find(&obstacle); hole != map->holes.end()) {
            map->cache->removeObstacle(hole->second.ref);
            map->holes.erase(hole);
            bool upToDate = false;
            map->cache->update(0.0f, map->mesh, &upToDate);
        }
    }
}

void NavigationWorld::updateObstacles(float deltaSeconds)
{
    for (const NodeId id : m_regions) {
        const auto* region = scene().find<NavigationRegion3D>(NodeRef{id});
        Map* map = region && region->activeInHierarchy() ? mapOf(*region) : nullptr;
        if (!map || !map->cache) {
            continue;
        }
        for (const NavigationObstacle* obstacle : m_obstacles) {
            const auto* node = dynamic_cast<const Node3D*>(obstacle->owner());
            if (!node || !obstacle->activeAndEnabled()) {
                continue;
            }
            const Vec3 center = node->worldPosition();
            const Mat4& world = node->worldMatrix();
            const Vec3 scale(glm::length(Vec3(world[0])), glm::length(Vec3(world[1])), glm::length(Vec3(world[2])));
            const Vec3 half = obstacle->size * scale * 0.5f + Vec3(map->agentRadius, 0.0f, map->agentRadius);
            const float yaw = yawDegreesOf(node->worldForward());
            auto& hole = map->holes[obstacle];
            const bool moved = hole.ref == 0 || glm::length(center - hole.center) > kObstacleMoveTolerance
                               || glm::length(half - hole.halfExtents) > kObstacleMoveTolerance
                               || std::abs(math::wrapDegrees(yaw - hole.yaw)) > kObstacleTurnTolerance;
            if (!moved) {
                continue;
            }
            if (hole.ref != 0) {
                map->cache->removeObstacle(hole.ref);
            }
            // Угол Detour - поворот вокруг +Y (против часовой, если смотреть
            // сверху), а yaw узла растёт вправо: знак обратный.
            dtObstacleRef ref = 0;
            const auto detourCenter = toDetour(center);
            const auto detourHalf = toDetour(half);
            map->cache->addBoxObstacle(detourCenter.data(), detourHalf.data(), glm::radians(-yaw), &ref);
            hole = {.ref = ref, .center = center, .halfExtents = half, .yaw = yaw};
        }
        bool upToDate = false;
        map->cache->update(deltaSeconds, map->mesh, &upToDate);
    }
}

} // namespace yqlora
