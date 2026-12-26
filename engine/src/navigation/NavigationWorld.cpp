#include "yqlora/navigation/NavigationWorld.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/navigation/NavigationMeshData.hpp"
#include "yqlora/navigation/NavigationRegion3D.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"

#include <DetourAlloc.h>
#include <DetourNavMesh.h>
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

std::array<float, 3> toDetour(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

Vec3 fromDetour(const float* v)
{
    return {v[0], v[1], v[2]};
}

} // namespace

struct NavigationWorld::Map {
    Map() = default;
    Map(const Map&) = delete;
    Map& operator=(const Map&) = delete;

    ~Map()
    {
        dtFreeNavMeshQuery(query);
        dtFreeNavMesh(mesh);
    }

    std::uint64_t revision = 0;
    dtNavMesh* mesh = nullptr;
    dtNavMeshQuery* query = nullptr;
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
        return map.get();
    }
    const NavigationMeshData& data = *loaded.data;
    auto built = std::make_unique<Map>();
    built->revision = loaded.revision;
    built->mesh = dtAllocNavMesh();
    built->query = dtAllocNavMeshQuery();
    dtNavMeshParams params{};
    const auto origin = toDetour(data.origin);
    std::memcpy(params.orig, origin.data(), sizeof(params.orig));
    params.tileWidth = data.tileSize;
    params.tileHeight = data.tileSize;
    params.maxTiles = std::max(data.maxTiles, 1);
    params.maxPolys = std::max(data.maxPolygons, 1);
    if (!built->mesh || !built->query || dtStatusFailed(built->mesh->init(&params))) {
        log::error("Navigation: the map of '{}' cannot be built", region.name());
        map.reset();

        return nullptr;
    }
    for (const std::vector<std::uint8_t>& tile : data.tiles) {
        // Detour владеет копией тайла и освобождает её сам.
        auto* bytes = static_cast<unsigned char*>(dtAlloc(static_cast<int>(tile.size()), DT_ALLOC_PERM));
        if (!bytes) {
            continue;
        }
        std::memcpy(bytes, tile.data(), tile.size());
        if (dtStatusFailed(built->mesh->addTile(bytes, static_cast<int>(tile.size()), DT_TILE_FREE_DATA, 0, nullptr))) {
            dtFree(bytes);
        }
    }
    if (dtStatusFailed(built->query->init(built->mesh, kSearchNodes))) {
        map.reset();

        return nullptr;
    }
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
    Map* map = mapFor({from, to}, kDefaultNavigationSearchDistance);
    if (!map) {
        return {};
    }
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
        &map->filter,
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

} // namespace yqlora
