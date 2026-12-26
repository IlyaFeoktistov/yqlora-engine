#include "yqlora/import/NavigationBake.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/navigation/NavigationLink3D.hpp"
#include "yqlora/navigation/NavigationRegion3D.hpp"
#include "yqlora/navigation/NavigationSettings.hpp"
#include "yqlora/navigation/NavigationSurface.hpp"
#include "yqlora/physics/PhysicsQuery.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/scene/Scene.hpp"

#include <DetourAlloc.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <Recast.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>

namespace yqlora {

namespace {

// Многоугольники карты - не больше шести углов (столько держит Detour).
constexpr int kVerticesPerPolygon = 6;
// Отрезок края карты - не длиннее этого, м: длинные края хуже обходят углы.
constexpr float kMaxEdgeLength = 12.0f;
// Насколько контур может отойти от краёв клеток, в клетках.
constexpr float kMaxContourError = 1.3f;
// Островки меньше этого (в клетках) выбрасываются, а области меньше второго
// числа сливаются с соседями.
constexpr int kMinRegionSide = 8;
constexpr int kMergeRegionSide = 20;
// Подробный меш высоты: шаг выборки в клетках и допуск по высоте в слоях.
constexpr float kDetailSampleCells = 6.0f;
constexpr float kDetailSampleError = 1.0f;
// Поля тайла за его краем в клетках сверх радиуса агента: края соседних
// тайлов сходятся.
constexpr int kTileBorderExtra = 3;
// Номер многоугольника Detour - 22 бита на тайл и многоугольник вместе.
constexpr int kPolygonRefBits = 22;
constexpr int kMaxTileBits = 14;
// Предел вершин тайла: Detour хранит номер вершины в 16 битах.
constexpr int kMaxTileVertices = 0xFFFF;

template <typename T, void (*Free)(T*)>
struct RecastFree {
    void operator()(T* object) const
    {
        Free(object);
    }
};

using Heightfield = std::unique_ptr<rcHeightfield, RecastFree<rcHeightfield, rcFreeHeightField>>;
using CompactHeightfield = std::
    unique_ptr<rcCompactHeightfield, RecastFree<rcCompactHeightfield, rcFreeCompactHeightfield>>;
using ContourSet = std::unique_ptr<rcContourSet, RecastFree<rcContourSet, rcFreeContourSet>>;
using PolyMesh = std::unique_ptr<rcPolyMesh, RecastFree<rcPolyMesh, rcFreePolyMesh>>;
using PolyMeshDetail = std::unique_ptr<rcPolyMeshDetail, RecastFree<rcPolyMeshDetail, rcFreePolyMeshDetail>>;

int vertexCount(const NavigationBakeInput& input)
{
    return static_cast<int>(input.vertices.size() / 3);
}

int triangleCount(const NavigationBakeInput& input)
{
    return static_cast<int>(input.triangles.size() / 3);
}

// Область треугольника узла ref: NavigationSurface ближайшего к нему узла
// ветки (сам узел или выше, до корня области); без него - Walkable (0).
std::uint8_t areaOf(const Scene& scene, const NodeRef& ref, const Node& root, const NavigationSettings& settings)
{
    for (const Node* node = scene.find(ref); node; node = node->parent()) {
        if (const auto* surface = node->getComponent<NavigationSurface>()) {
            const int index = settings.areaIndex(surface->area);
            if (index < 0) {
                log::warn(
                    "Navigation: area '{}' of '{}' is not in the project settings, baked as Walkable",
                    surface->area,
                    node->name()
                );
            }

            return static_cast<std::uint8_t>(std::max(index, 0));
        }
        if (node == &root) {
            break;
        }
    }

    return 0;
}

// Связи ветки node: концы в мире, область по имени из настроек.
void collectLinks(const Node& node, const NavigationSettings& settings, std::vector<NavigationLinkData>& links)
{
    if (const auto* link = dynamic_cast<const NavigationLink3D*>(&node); link && link->activeInHierarchy()) {
        links.push_back({
            .start = link->worldPosition(),
            .end = link->worldEnd(),
            .radius = link->radius,
            .area = static_cast<std::uint8_t>(std::max(settings.areaIndex(link->area), 0)),
            .kind = link->kind,
            .bidirectional = link->bidirectional,
            .speed = link->speed,
            .jumpHeight = link->jumpHeight,
        });
    }
    for (const auto& child : node.children()) {
        collectLinks(*child, settings, links);
    }
}

bool inBranch(const Scene& scene, const NodeRef& ref, const Node& root)
{
    for (const Node* node = scene.find(ref); node; node = node->parent()) {
        if (node == &root) {
            return true;
        }
    }

    return false;
}

// Настройки Recast: размеры агента - в клетках.
rcConfig configFor(const NavigationBakeInput& input)
{
    rcConfig config{};
    config.cs = input.cellSize;
    config.ch = input.cellHeight;
    config.walkableSlopeAngle = input.maxSlope;
    config.walkableHeight = static_cast<int>(std::ceil(input.agentHeight / config.ch));
    config.walkableClimb = static_cast<int>(std::floor(input.stepHeight / config.ch));
    config.walkableRadius = static_cast<int>(std::ceil(input.agentRadius / config.cs));
    config.maxEdgeLen = static_cast<int>(kMaxEdgeLength / config.cs);
    config.maxSimplificationError = kMaxContourError;
    config.minRegionArea = kMinRegionSide * kMinRegionSide;
    config.mergeRegionArea = kMergeRegionSide * kMergeRegionSide;
    config.maxVertsPerPoly = kVerticesPerPolygon;
    config.tileSize = input.tileCells;
    config.borderSize = config.walkableRadius + kTileBorderExtra;
    config.width = config.tileSize + config.borderSize * 2;
    config.height = config.width;
    config.detailSampleDist = config.cs * kDetailSampleCells;
    config.detailSampleMaxError = config.ch * kDetailSampleError;

    return config;
}

// Тайл (x, y) сетки с углом bounds: байты Detour; пусто - в тайле ходить негде.
std::vector<std::uint8_t> bakeTile(
    rcContext& context,
    rcConfig config,
    const NavigationBakeInput& input,
    const float* bounds,
    int x,
    int y
)
{
    const float tileWorld = static_cast<float>(config.tileSize) * config.cs;
    const float border = static_cast<float>(config.borderSize) * config.cs;
    config.bmin[0] = bounds[0] + static_cast<float>(x) * tileWorld - border;
    config.bmin[1] = bounds[1];
    config.bmin[2] = bounds[2] + static_cast<float>(y) * tileWorld - border;
    config.bmax[0] = bounds[0] + static_cast<float>(x + 1) * tileWorld + border;
    config.bmax[1] = bounds[4];
    config.bmax[2] = bounds[2] + static_cast<float>(y + 1) * tileWorld + border;

    Heightfield heightfield(rcAllocHeightfield());
    if (!heightfield
        || !rcCreateHeightfield(
            &context,
            *heightfield,
            config.width,
            config.height,
            config.bmin,
            config.bmax,
            config.cs,
            config.ch
        )) {
        return {};
    }
    std::vector<unsigned char> areas(static_cast<std::size_t>(triangleCount(input)), RC_NULL_AREA);
    rcMarkWalkableTriangles(
        &context,
        config.walkableSlopeAngle,
        input.vertices.data(),
        vertexCount(input),
        input.triangles.data(),
        triangleCount(input),
        areas.data()
    );
    // Проходимые треугольники - номер их области плюс один (0 у Recast -
    // непроходимо). Где поверхности сливаются в одну клетку, Recast берёт
    // больший номер: своя область перекрывает Walkable, а из своих - та, что
    // ниже в списке настроек.
    for (std::size_t i = 0; i < areas.size(); ++i) {
        if (areas[i] == RC_WALKABLE_AREA) {
            areas[i] = static_cast<unsigned char>((i < input.areas.size() ? input.areas[i] : 0) + 1);
        }
    }
    if (!rcRasterizeTriangles(
            &context,
            input.vertices.data(),
            vertexCount(input),
            input.triangles.data(),
            areas.data(),
            triangleCount(input),
            *heightfield,
            config.walkableClimb
        )) {
        return {};
    }
    rcFilterLowHangingWalkableObstacles(&context, config.walkableClimb, *heightfield);
    rcFilterLedgeSpans(&context, config.walkableHeight, config.walkableClimb, *heightfield);
    rcFilterWalkableLowHeightSpans(&context, config.walkableHeight, *heightfield);

    CompactHeightfield compact(rcAllocCompactHeightfield());
    if (!compact
        || !rcBuildCompactHeightfield(&context, config.walkableHeight, config.walkableClimb, *heightfield, *compact)
        || !rcErodeWalkableArea(&context, config.walkableRadius, *compact) || !rcBuildDistanceField(&context, *compact)
        || !rcBuildRegions(&context, *compact, config.borderSize, config.minRegionArea, config.mergeRegionArea)) {
        return {};
    }
    ContourSet contours(rcAllocContourSet());
    if (!contours || !rcBuildContours(&context, *compact, config.maxSimplificationError, config.maxEdgeLen, *contours)
        || contours->nconts == 0) {
        return {};
    }
    PolyMesh polygons(rcAllocPolyMesh());
    PolyMeshDetail detail(rcAllocPolyMeshDetail());
    if (!polygons || !detail || !rcBuildPolyMesh(&context, *contours, config.maxVertsPerPoly, *polygons)
        || !rcBuildPolyMeshDetail(
            &context,
            *polygons,
            *compact,
            config.detailSampleDist,
            config.detailSampleMaxError,
            *detail
        )
        || polygons->npolys == 0 || polygons->nverts >= kMaxTileVertices) {
        return {};
    }
    // Области Detour - номера раздела Navigation (Walkable - 0); флаг
    // многоугольника - бит его области, по нему агент исключает области.
    for (int i = 0; i < polygons->npolys; ++i) {
        polygons->areas[i] = static_cast<unsigned char>(polygons->areas[i] - 1);
        polygons->flags[i] = static_cast<unsigned short>(1u << polygons->areas[i]);
    }

    dtNavMeshCreateParams params{};
    params.verts = polygons->verts;
    params.vertCount = polygons->nverts;
    params.polys = polygons->polys;
    params.polyAreas = polygons->areas;
    params.polyFlags = polygons->flags;
    params.polyCount = polygons->npolys;
    params.nvp = polygons->nvp;
    params.detailMeshes = detail->meshes;
    params.detailVerts = detail->verts;
    params.detailVertsCount = detail->nverts;
    params.detailTris = detail->tris;
    params.detailTriCount = detail->ntris;
    // Связи: каждый тайл берёт те, что начинаются в нём (Detour отбирает сам).
    std::vector<float> linkVertices;
    std::vector<float> linkRadii;
    std::vector<unsigned short> linkFlags;
    std::vector<unsigned char> linkAreas;
    std::vector<unsigned char> linkDirections;
    std::vector<unsigned int> linkIds;
    for (std::size_t i = 0; i < input.links.size(); ++i) {
        const NavigationLinkData& link = input.links[i];
        linkVertices.insert(
            linkVertices.end(),
            {link.start.x, link.start.y, link.start.z, link.end.x, link.end.y, link.end.z}
        );
        linkRadii.push_back(link.radius);
        linkFlags.push_back(static_cast<unsigned short>(1u << link.area));
        linkAreas.push_back(link.area);
        linkDirections.push_back(link.bidirectional ? DT_OFFMESH_CON_BIDIR : 0);
        linkIds.push_back(static_cast<unsigned int>(i));
    }
    params.offMeshConVerts = linkVertices.data();
    params.offMeshConRad = linkRadii.data();
    params.offMeshConFlags = linkFlags.data();
    params.offMeshConAreas = linkAreas.data();
    params.offMeshConDir = linkDirections.data();
    params.offMeshConUserID = linkIds.data();
    params.offMeshConCount = static_cast<int>(input.links.size());
    params.walkableHeight = input.agentHeight;
    params.walkableRadius = input.agentRadius;
    params.walkableClimb = input.stepHeight;
    params.tileX = x;
    params.tileY = y;
    params.tileLayer = 0;
    std::copy_n(polygons->bmin, 3, params.bmin);
    std::copy_n(polygons->bmax, 3, params.bmax);
    params.cs = config.cs;
    params.ch = config.ch;
    params.buildBvTree = true;
    unsigned char* bytes = nullptr;
    int size = 0;
    if (!dtCreateNavMeshData(&params, &bytes, &size)) {
        return {};
    }
    std::vector<std::uint8_t> tile(bytes, bytes + size);
    dtFree(bytes);

    return tile;
}

} // namespace

NavigationBakeInput navigationBakeInput(Scene& scene, const NavigationRegion3D& region)
{
    NavigationBakeInput input{
        .vertices = {},
        .triangles = {},
        .agentRadius = region.agentRadius,
        .agentHeight = region.agentHeight,
        .maxSlope = region.maxSlope,
        .stepHeight = region.stepHeight,
        .cellSize = region.cellSize,
        .cellHeight = region.cellHeight,
        .tileCells = region.tileCells,
    };
    PhysicsWorld* physics = scene.system<PhysicsWorld>();
    if (!physics) {
        return input;
    }
    const NavigationSettings& settings = navigationSettingsOf(scene.services());
    collectLinks(region, settings, input.links);
    physics->forEachStaticTriangle(region.layers, [&](const StaticTriangle& triangle) {
        if (!inBranch(scene, triangle.node, region)) {
            return;
        }
        input.areas.push_back(areaOf(scene, triangle.node, region, settings));
        for (const Vec3& corner : triangle.vertices) {
            input.triangles.push_back(vertexCount(input));
            input.vertices.insert(input.vertices.end(), {corner.x, corner.y, corner.z});
        }
    });

    return input;
}

std::optional<NavigationMeshData> bakeNavigation(
    const NavigationBakeInput& input,
    std::string& error,
    const std::atomic<bool>* cancel,
    const std::function<void(float)>& progress
)
{
    if (input.triangles.empty()) {
        error = "the region has no static colliders to walk on";

        return std::nullopt;
    }
    rcContext context(false);
    const rcConfig config = configFor(input);
    float bounds[6]{};
    rcCalcBounds(input.vertices.data(), vertexCount(input), bounds, bounds + 3);
    int gridWidth = 0;
    int gridHeight = 0;
    rcCalcGridSize(bounds, bounds + 3, config.cs, &gridWidth, &gridHeight);
    const int tilesX = (gridWidth + config.tileSize - 1) / config.tileSize;
    const int tilesY = (gridHeight + config.tileSize - 1) / config.tileSize;
    const auto tileCount = static_cast<unsigned>(std::max(tilesX * tilesY, 1));
    const int tileBits = std::min(std::bit_width(std::bit_ceil(tileCount)) - 1, kMaxTileBits);

    NavigationMeshData data;
    data.origin = {bounds[0], bounds[1], bounds[2]};
    data.tileSize = static_cast<float>(config.tileSize) * config.cs;
    data.maxTiles = 1 << tileBits;
    data.maxPolygons = 1 << (kPolygonRefBits - tileBits);
    data.links = input.links;
    int done = 0;
    for (int y = 0; y < tilesY; ++y) {
        for (int x = 0; x < tilesX; ++x) {
            if (cancel && *cancel) {
                return std::nullopt;
            }
            std::vector<std::uint8_t> tile = bakeTile(context, config, input, bounds, x, y);
            if (!tile.empty()) {
                data.tiles.push_back(std::move(tile));
            }
            if (progress) {
                progress(static_cast<float>(++done) / static_cast<float>(tileCount));
            }
        }
    }
    if (data.tiles.empty()) {
        error = "nothing in the region is walkable for an agent of this size";

        return std::nullopt;
    }

    return data;
}

std::optional<NavigationMeshData> bakeNavigation(Scene& scene, const NavigationRegion3D& region, std::string& error)
{
    if (!scene.system<PhysicsWorld>()) {
        error = "the scene has no physics to bake from";

        return std::nullopt;
    }

    return bakeNavigation(navigationBakeInput(scene, region), error);
}

} // namespace yqlora
