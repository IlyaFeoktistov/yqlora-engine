#include "yqlora/terrain/Terrain.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/WorkerPool.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainDetails.hpp"
#include "yqlora/terrain/TerrainEditing.hpp"
#include "yqlora/terrain/TerrainSurface.hpp"
#include "yqlora/terrain/TerrainSystem.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace yqlora {

// Копия ресурса id ревизии revision с правками; другой id или ревизия у
// ресурса - копия устарела и больше не берётся.
struct Terrain::Edited {
    std::unique_ptr<TerrainData> data;
    ResourceId id = 0;
    std::uint64_t revision = 0;
    TerrainEditLog log;
};

namespace {

LoadedData<TerrainData> loadedOf(const Component& component, ResourceId id)
{
    const Node* node = component.owner();
    const Scene* scene = node ? node->scene() : nullptr;
    if (!scene || id == 0) {
        return {};
    }

    return scene->services().resources().get<TerrainData>(id);
}

// Отсчёты с местами (first + i) * step по оси, попавшие в [low, high] и в
// [0, last]; пусто - ни одного.
std::optional<std::pair<int, int>> indicesWithin(float low, float high, float step, float first, int last)
{
    const int from = std::max(0, static_cast<int>(std::ceil(low / step - first)));
    const int to = std::min(last, static_cast<int>(std::floor(high / step - first)));
    if (from > to) {
        return std::nullopt;
    }

    return std::pair{from, to};
}

// Середина текселя i карты весов и плотности - в (i + 0.5) шагах карты.
constexpr float kTexelCentre = 0.5f;

// Сетка карты map: шагов на сторону, место первого значения в шагах (у
// текселей - середина) и последний номер.
struct MapGrid {
    int cells = 0;
    float first = 0.0f;
    int last = 0;
};

MapGrid gridOf(const TerrainSettings& settings, TerrainMapKind map)
{
    switch (map) {
    case TerrainMapKind::Heights:
    case TerrainMapKind::Holes: return {settings.resolution, 0.0f, settings.resolution};
    case TerrainMapKind::Weights: return {settings.weightResolution, kTexelCentre, settings.weightResolution - 1};
    case TerrainMapKind::Details: return {settings.detailResolution, kTexelCentre, settings.detailResolution - 1};
    }

    return {};
}

// Отсчёты или тексели карты map в квадрате мира со стороной 2 * radius.
std::optional<TerrainRegion> regionAround(
    const Terrain& terrainComponent,
    float x,
    float z,
    float radius,
    TerrainMapKind map
)
{
    const TerrainData* terrain = terrainComponent.terrainData();
    const auto* node = dynamic_cast<const Node3D*>(terrainComponent.owner());
    if (!terrain || !node || radius < 0.0f) {
        return std::nullopt;
    }
    // Квадрат мира в осях ландшафта: при повороте узла - его рамка.
    const Mat4 toLocal = glm::inverse(node->worldMatrix());
    Vec2 low(std::numeric_limits<float>::max());
    Vec2 high(std::numeric_limits<float>::lowest());
    for (const float dx : {-radius, radius}) {
        for (const float dz : {-radius, radius}) {
            const Vec4 corner = toLocal * Vec4(x + dx, 0.0f, z + dz, 1.0f);
            low = glm::min(low, Vec2(corner.x, corner.z));
            high = glm::max(high, Vec2(corner.x, corner.z));
        }
    }
    const MapGrid grid = gridOf(terrain->settings, map);
    const float step = terrain->settings.size / static_cast<float>(grid.cells);
    const auto alongX = indicesWithin(low.x, high.x, step, grid.first, grid.last);
    const auto alongZ = indicesWithin(low.y, high.y, step, grid.first, grid.last);
    if (!alongX || !alongZ) {
        return std::nullopt;
    }

    return TerrainRegion{
        .x = alongX->first,
        .z = alongZ->first,
        .width = alongX->second - alongX->first + 1,
        .height = alongZ->second - alongZ->first + 1,
    };
}

} // namespace

TerrainSystem::TerrainSystem(Scene& scene)
    : SceneSystem(scene)
{
}

// Поток уходит раньше ячеек: его задачи держат только общее состояние ячеек.
TerrainSystem::~TerrainSystem()
{
    m_workers.reset();
}

const TerrainDetailCells* TerrainSystem::detailCells(const Terrain& terrain, const Vec3& viewer) const
{
    const TerrainData* data = terrain.terrainData();
    const auto* node = dynamic_cast<const Node3D*>(terrain.owner());
    if (!data || !node || std::ranges::find(m_terrains, &terrain) == m_terrains.end()) {
        return nullptr;
    }
    if (!m_workers) {
        m_workers = std::make_unique<WorkerPool>(1);
    }
    std::unique_ptr<TerrainDetailCells>& cells = m_details[&terrain];
    if (!cells) {
        cells = std::make_unique<TerrainDetailCells>();
    }
    const Vec3 local(glm::inverse(node->worldMatrix()) * Vec4(viewer, 1.0f));
    cells->update(*data, terrain.dataRevision(), &terrain.edits(), local, *m_workers);

    return cells.get();
}

void TerrainSystem::finishDetails() const
{
    for (const auto& [terrain, cells] : m_details) {
        cells->finish();
    }
}

void TerrainSystem::add(Terrain& terrain)
{
    if (std::ranges::find(m_terrains, &terrain) == m_terrains.end()) {
        m_terrains.push_back(&terrain);
    }
}

void TerrainSystem::remove(const Terrain& terrain)
{
    std::erase(m_terrains, &terrain);
    m_details.erase(&terrain);
}

Terrain::Terrain()
    : m_edited(std::make_unique<Edited>())
{
}

Terrain::~Terrain() = default;

const TerrainData* Terrain::terrainData() const
{
    const LoadedData<TerrainData> loaded = loadedOf(*this, data.id);
    if (!loaded) {
        return nullptr;
    }
    if (m_edited->data && m_edited->id == data.id && m_edited->revision == loaded.revision) {
        return m_edited->data.get();
    }

    return loaded.data;
}

std::uint64_t Terrain::dataRevision() const
{
    return loadedOf(*this, data.id).revision;
}

const TerrainEditLog& Terrain::edits() const
{
    return m_edited->log;
}

TerrainData* Terrain::editableData()
{
    const LoadedData<TerrainData> loaded = loadedOf(*this, data.id);
    if (!loaded) {
        return nullptr;
    }
    if (!m_edited->data || m_edited->id != data.id || m_edited->revision != loaded.revision) {
        m_edited->data = std::make_unique<TerrainData>(*loaded.data);
        m_edited->id = data.id;
        m_edited->revision = loaded.revision;
    }

    return m_edited->data.get();
}

std::optional<Vec2> Terrain::localOf(float x, float z) const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!node) {
        return std::nullopt;
    }
    const Vec4 local = glm::inverse(node->worldMatrix()) * Vec4(x, 0.0f, z, 1.0f);

    return Vec2(local.x, local.z);
}

std::optional<float> Terrain::heightAt(float x, float z) const
{
    const TerrainData* terrain = terrainData();
    const std::optional<Vec2> local = localOf(x, z);
    if (!terrain || !local) {
        return std::nullopt;
    }
    const std::optional<TerrainSurfacePoint> point = terrainSurfaceAt(*terrain, *local);
    if (!point) {
        return std::nullopt;
    }
    const Mat4& world = static_cast<const Node3D*>(owner())->worldMatrix();

    return (world * Vec4(local->x, point->height, local->y, 1.0f)).y;
}

std::optional<Vec3> Terrain::normalAt(float x, float z) const
{
    const TerrainData* terrain = terrainData();
    const std::optional<Vec2> local = localOf(x, z);
    if (!terrain || !local) {
        return std::nullopt;
    }
    const std::optional<TerrainSurfacePoint> point = terrainSurfaceAt(*terrain, *local);
    if (!point) {
        return std::nullopt;
    }
    const Mat3 normalMatrix = glm::transpose(glm::inverse(Mat3(static_cast<const Node3D*>(owner())->worldMatrix())));

    return glm::normalize(normalMatrix * point->normal);
}

std::vector<float> Terrain::layerWeightsAt(float x, float z) const
{
    const TerrainData* terrain = terrainData();
    const std::optional<Vec2> local = localOf(x, z);

    return terrain && local ? terrainLayerWeightsAt(*terrain, *local) : std::vector<float>{};
}

int Terrain::layerAt(float x, float z) const
{
    const TerrainData* terrain = terrainData();
    const std::optional<Vec2> local = localOf(x, z);

    return terrain && local ? terrainLayerAt(*terrain, *local) : kNoTerrainLayer;
}

bool Terrain::holeAt(float x, float z) const
{
    const TerrainData* terrain = terrainData();
    const std::optional<Vec2> local = localOf(x, z);

    return terrain && local && terrainHoleAt(*terrain, *local);
}

std::optional<Terrain::Hit> Terrain::raycast(const Vec3& origin, const Vec3& direction, float maxDistance) const
{
    const TerrainData* terrain = terrainData();
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!terrain || !node || glm::length(direction) <= 0.0f) {
        return std::nullopt;
    }
    // В осях ландшафта расстояния другие при масштабе: ищем по отрезку луча.
    const Mat4& world = node->worldMatrix();
    const Mat4 toLocal = glm::inverse(world);
    const Vec3 localOrigin(toLocal * Vec4(origin, 1.0f));
    const Vec3 localEnd(toLocal * Vec4(origin + glm::normalize(direction) * maxDistance, 1.0f));
    const float localLength = glm::length(localEnd - localOrigin);
    if (localLength <= 0.0f) {
        return std::nullopt;
    }
    const Vec3 localDirection = (localEnd - localOrigin) / localLength;
    const std::optional<float> t = terrainRaycast(*terrain, localOrigin, localDirection, localLength);
    if (!t) {
        return std::nullopt;
    }
    const Vec3 local = localOrigin + localDirection * *t;
    const Vec3 point(world * Vec4(local, 1.0f));
    const std::optional<Vec3> normal = normalAt(point.x, point.z);

    return Hit{
        .point = point,
        .normal = normal.value_or(math::kWorldUp),
        .distance = glm::length(point - origin),
    };
}

std::optional<TerrainRegion> Terrain::heightRegionAround(float x, float z, float radius) const
{
    return regionAround(*this, x, z, radius, TerrainMapKind::Heights);
}

std::optional<TerrainRegion> Terrain::weightRegionAround(float x, float z, float radius) const
{
    return regionAround(*this, x, z, radius, TerrainMapKind::Weights);
}

std::optional<Vec3> Terrain::heightSamplePosition(int x, int z) const
{
    const TerrainData* terrain = terrainData();
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!terrain || !node) {
        return std::nullopt;
    }
    const TerrainSettings& settings = terrain->settings;
    const int samples = terrainSamples(settings);
    if (x < 0 || z < 0 || x >= samples || z >= samples) {
        return std::nullopt;
    }
    const float spacing = settings.size / static_cast<float>(settings.resolution);
    const float height = terrainHeight(settings, terrain->heights[static_cast<std::size_t>(z * samples + x)]);
    const Vec3 local(static_cast<float>(x) * spacing, height, static_cast<float>(z) * spacing);

    return Vec3(node->worldMatrix() * Vec4(local, 1.0f));
}

std::optional<Vec3> Terrain::weightTexelPosition(int x, int z) const
{
    return texelPosition(TerrainMapKind::Weights, x, z);
}

std::optional<TerrainRegion> Terrain::detailRegionAround(float x, float z, float radius) const
{
    return regionAround(*this, x, z, radius, TerrainMapKind::Details);
}

std::optional<Vec3> Terrain::detailTexelPosition(int x, int z) const
{
    return texelPosition(TerrainMapKind::Details, x, z);
}

std::optional<Vec3> Terrain::texelPosition(TerrainMapKind map, int x, int z) const
{
    const TerrainData* terrain = terrainData();
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!terrain || !node) {
        return std::nullopt;
    }
    const int texels = gridOf(terrain->settings, map).cells;
    if (x < 0 || z < 0 || x >= texels || z >= texels) {
        return std::nullopt;
    }
    const float step = terrain->settings.size / static_cast<float>(texels);
    const Vec2 local((static_cast<float>(x) + kTexelCentre) * step, (static_cast<float>(z) + kTexelCentre) * step);
    const std::optional<TerrainSurfacePoint> point = terrainSurfaceAt(*terrain, local);
    if (!point) {
        return std::nullopt;
    }

    return Vec3(node->worldMatrix() * Vec4(local.x, point->height, local.y, 1.0f));
}

bool Terrain::setHeights(const TerrainRegion& region, std::span<const float> heights)
{
    TerrainData* terrain = editableData();
    if (!terrain || !setTerrainHeights(*terrain, region, heights)) {
        return false;
    }
    m_edited->log.add(TerrainMapKind::Heights, region);

    return true;
}

bool Terrain::setLayerWeights(int layer, const TerrainRegion& region, std::span<const float> weights)
{
    TerrainData* terrain = editableData();
    if (!terrain || !setTerrainLayerWeights(*terrain, layer, region, weights)) {
        return false;
    }
    m_edited->log.add(TerrainMapKind::Weights, region);

    return true;
}

bool Terrain::setDetailDensity(int kind, const TerrainRegion& region, std::span<const float> densities)
{
    TerrainData* terrain = editableData();
    if (!terrain || !setTerrainDetailDensity(*terrain, kind, region, densities)) {
        return false;
    }
    m_edited->log.add(TerrainMapKind::Details, region);

    return true;
}

bool Terrain::setHoles(const TerrainRegion& region, std::span<const std::uint8_t> holes)
{
    TerrainData* terrain = editableData();
    if (!terrain || !setTerrainHoles(*terrain, region, holes)) {
        return false;
    }
    m_edited->log.add(TerrainMapKind::Holes, region);

    return true;
}

void Terrain::onEnterScene()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (TerrainSystem* terrains = scene ? scene->system<TerrainSystem>() : nullptr) {
        terrains->add(*this);
    }
}

void Terrain::onExitScene()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (TerrainSystem* terrains = scene ? scene->system<TerrainSystem>() : nullptr) {
        terrains->remove(*this);
    }
}

} // namespace yqlora
