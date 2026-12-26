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

#include "yqlora/navigation/NavigationTileCache.hpp"
#include <DetourAlloc.h>

#include <DetourTileCacheBuilder.h>
#include <Recast.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <memory>

namespace yqlora {

namespace {

// Поля тайла за его краем в клетках сверх радиуса агента: края соседних
// тайлов сходятся.
constexpr int kTileBorderExtra = 3;
// Номер многоугольника Detour - 22 бита на тайл и многоугольник вместе.
constexpr int kPolygonRefBits = 22;
constexpr int kMaxTileBits = 14;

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
using LayerSet = std::unique_ptr<rcHeightfieldLayerSet, RecastFree<rcHeightfieldLayerSet, rcFreeHeightfieldLayerSet>>;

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
    config.tileSize = input.tileCells;
    config.borderSize = config.walkableRadius + kTileBorderExtra;
    config.width = config.tileSize + config.borderSize * 2;
    config.height = config.width;

    return config;
}

// Слои тайла (x, y) сетки с углом bounds; пусто - в тайле ходить негде.
std::vector<NavigationLayerData> bakeTile(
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
    LayerSet layerSet(rcAllocHeightfieldLayerSet());
    if (!compact || !layerSet
        || !rcBuildCompactHeightfield(&context, config.walkableHeight, config.walkableClimb, *heightfield, *compact)
        || !rcErodeWalkableArea(&context, config.walkableRadius, *compact)
        || !rcBuildHeightfieldLayers(&context, *compact, config.borderSize, config.walkableHeight, *layerSet)) {
        return {};
    }
    NavigationTileCompressor compressor;
    std::vector<NavigationLayerData> layers;
    for (int i = 0; i < layerSet->nlayers; ++i) {
        const rcHeightfieldLayer& layer = layerSet->layers[i];
        dtTileCacheLayerHeader header{};
        header.magic = DT_TILECACHE_MAGIC;
        header.version = DT_TILECACHE_VERSION;
        header.tx = x;
        header.ty = y;
        header.tlayer = i;
        dtVcopy(header.bmin, layer.bmin);
        dtVcopy(header.bmax, layer.bmax);
        header.width = static_cast<unsigned char>(layer.width);
        header.height = static_cast<unsigned char>(layer.height);
        header.minx = static_cast<unsigned char>(layer.minx);
        header.maxx = static_cast<unsigned char>(layer.maxx);
        header.miny = static_cast<unsigned char>(layer.miny);
        header.maxy = static_cast<unsigned char>(layer.maxy);
        header.hmin = static_cast<unsigned short>(layer.hmin);
        header.hmax = static_cast<unsigned short>(layer.hmax);
        unsigned char* bytes = nullptr;
        int size = 0;
        if (dtStatusFailed(
                dtBuildTileCacheLayer(&compressor, &header, layer.heights, layer.areas, layer.cons, &bytes, &size)
            )) {
            continue;
        }
        layers.push_back({.x = x, .y = y, .layer = i, .bytes = std::vector<std::uint8_t>(bytes, bytes + size)});
        dtFree(bytes);
    }

    return layers;
}

} // namespace

NavigationBakeInput navigationBakeInput(Scene& scene, const NavigationRegion3D& region)
{
    NavigationBakeInput input{
        .vertices = {},
        .triangles = {},
        .areas = {},
        .links = {},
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
    const int tileBits = std::min(
        std::bit_width(std::bit_ceil(tileCount * static_cast<unsigned>(kExpectedLayersPerTile))) - 1,
        kMaxTileBits
    );

    NavigationMeshData data;
    data.origin = {bounds[0], bounds[1], bounds[2]};
    data.cellSize = config.cs;
    data.cellHeight = config.ch;
    data.tileCells = config.tileSize;
    data.agentRadius = input.agentRadius;
    data.agentHeight = input.agentHeight;
    data.stepHeight = input.stepHeight;
    data.maxTiles = 1 << tileBits;
    data.maxPolygons = 1 << (kPolygonRefBits - tileBits);
    data.links = input.links;
    int done = 0;
    for (int y = 0; y < tilesY; ++y) {
        for (int x = 0; x < tilesX; ++x) {
            if (cancel && *cancel) {
                return std::nullopt;
            }
            std::vector<NavigationLayerData> layers = bakeTile(context, config, input, bounds, x, y);
            std::ranges::move(layers, std::back_inserter(data.layers));
            if (progress) {
                progress(static_cast<float>(++done) / static_cast<float>(tileCount));
            }
        }
    }
    if (data.layers.empty()) {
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
