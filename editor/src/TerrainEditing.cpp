#include "yqlora/editor/TerrainEditing.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/Command.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ProjectFiles.hpp"
#include "yqlora/editor/ResourceInspection.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/editor/TerrainImages.hpp"
#include "yqlora/import/TerrainFileWriter.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/NodeTree.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainCollider.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainEditing.hpp"
#include "yqlora/terrain/TerrainSurface.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace yqlora::editor {

namespace {

// Номера карт по terrainMaps: высоты, дыры, затем веса по слоям.
constexpr int kHeightsMap = 0;
constexpr int kHolesMap = 1;
constexpr int kFirstWeightMap = 2;

// Далеко ли ищет кисть землю под курсором, метры.
constexpr float kBrushPickDistance = 20000.0f;

// Штрих кисти, дыры по мешам или ввод карты: плитки ресурсов до и после.
class TerrainStrokeCommand final : public Command {
public:
    explicit TerrainStrokeCommand(std::vector<TerrainResourceTiles> tiles)
        : m_tiles(std::move(tiles))
    {
    }

    bool apply(EditorSession& session) override
    {
        bool done = true;
        for (const TerrainResourceTiles& tiles : m_tiles) {
            done = session.terrainEditing().applyTiles(tiles, true) && done;
        }

        return done;
    }

    void revert(EditorSession& session) override
    {
        for (const TerrainResourceTiles& tiles : m_tiles) {
            session.terrainEditing().applyTiles(tiles, false);
        }
    }

    // Ресурс, а не сцена: отмена работает и после Stop.
    bool changesScene() const override
    {
        return false;
    }

private:
    std::vector<TerrainResourceTiles> m_tiles;
};

// Точка мира в осях узла ландшафта и обратно.
Vec3 toTerrain(const Terrain& terrain, const Vec3& world)
{
    const auto* node = static_cast<const Node3D*>(terrain.owner());

    return Vec3(glm::inverse(node->worldMatrix()) * Vec4(world, 1.0f));
}

Vec3 fromTerrain(const Terrain& terrain, const Vec3& local)
{
    const auto* node = static_cast<const Node3D*>(terrain.owner());

    return Vec3(node->worldMatrix() * Vec4(local, 1.0f));
}

// Область растёт до отсчёта (x, z).
void growRegion(std::optional<TerrainRegion>& region, int x, int z)
{
    if (!region) {
        region = TerrainRegion{.x = x, .z = z, .width = 1, .height = 1};

        return;
    }
    const int right = std::max(region->x + region->width, x + 1);
    const int far = std::max(region->z + region->height, z + 1);
    region->x = std::min(region->x, x);
    region->z = std::min(region->z, z);
    region->width = right - region->x;
    region->height = far - region->z;
}

// Все плитки карт, где data и changed разошлись.
TerrainResourceTiles changedTiles(ResourceId id, const TerrainData& data, const TerrainData& changed)
{
    TerrainResourceTiles result{.resource = id};
    const std::vector<TerrainMap<const std::uint8_t>> before = terrainMaps(data);
    const std::vector<TerrainMap<const std::uint8_t>> after = terrainMaps(changed);
    for (std::size_t map = 0; map < before.size() && map < after.size(); ++map) {
        const int perSide = terrainTilesPerSide(before[map].side);
        for (int tile = 0; tile < perSide * perSide; ++tile) {
            std::vector<std::uint8_t> was = terrainTileBytes(before[map], tile);
            std::vector<std::uint8_t> now = terrainTileBytes(after[map], tile);
            if (was != now) {
                result.tiles.push_back(
                    {.map = static_cast<int>(map), .tile = tile, .before = std::move(was), .after = std::move(now)}
                );
            }
        }
    }

    return result;
}

// Плитки карты со стороной side, которых касается область.
template <typename Each>
void forEachTile(int side, const TerrainRegion& region, Each&& each)
{
    const int perSide = terrainTilesPerSide(side);
    const int x0 = std::clamp(region.x / kTerrainTile, 0, perSide - 1);
    const int z0 = std::clamp(region.z / kTerrainTile, 0, perSide - 1);
    const int x1 = std::clamp((region.x + region.width - 1) / kTerrainTile, 0, perSide - 1);
    const int z1 = std::clamp((region.z + region.height - 1) / kTerrainTile, 0, perSide - 1);
    for (int z = z0; z <= z1; ++z) {
        for (int x = x0; x <= x1; ++x) {
            each(z * perSide + x);
        }
    }
}

// Высота старой карты в доле (u, v) стороны: по прямой между отсчётами.
float heightAtShare(const TerrainData& data, float u, float v)
{
    const TerrainSettings& settings = data.settings;
    const int samples = terrainSamples(settings);
    const float last = static_cast<float>(settings.resolution);
    const float gx = std::clamp(u * last, 0.0f, last);
    const float gz = std::clamp(v * last, 0.0f, last);
    const int x0 = std::min(static_cast<int>(gx), settings.resolution - 1);
    const int z0 = std::min(static_cast<int>(gz), settings.resolution - 1);
    const auto at = [&](int x, int z) {
        return terrainHeight(settings, data.heights[static_cast<std::size_t>(z * samples + x)]);
    };
    const float fx = gx - static_cast<float>(x0);
    const float fz = gz - static_cast<float>(z0);
    const float top = glm::mix(at(x0, z0), at(x0 + 1, z0), fx);
    const float bottom = glm::mix(at(x0, z0 + 1), at(x0 + 1, z0 + 1), fx);

    return glm::mix(top, bottom, fz);
}

// Какой старый слой (номер) стал новым слоем i; -1 - новый слой пуст. При
// том же числе слоёв - по месту (сменили текстуру слоя - веса остались),
// иначе - по ресурсу слоя.
std::vector<int> layerSources(
    const std::vector<Ref<TerrainLayerData>>& before,
    const std::vector<Ref<TerrainLayerData>>& after
)
{
    std::vector<int> sources(after.size(), -1);
    if (before.size() == after.size()) {
        for (std::size_t i = 0; i < after.size(); ++i) {
            sources[i] = static_cast<int>(i);
        }

        return sources;
    }
    std::vector<bool> taken(before.size(), false);
    for (std::size_t i = 0; i < after.size(); ++i) {
        for (std::size_t j = 0; j < before.size(); ++j) {
            if (!taken[j] && before[j].id == after[i].id) {
                sources[i] = static_cast<int>(j);
                taken[j] = true;
                break;
            }
        }
    }

    return sources;
}

// Сумма весов текселя - полная: без весов всё первому слою, иначе в той же
// пропорции, остаток округления - самому тяжёлому.
void normalizeTexel(std::vector<std::vector<std::uint8_t>>& weights, std::size_t texel)
{
    int sum = 0;
    std::size_t heaviest = 0;
    for (std::size_t layer = 0; layer < weights.size(); ++layer) {
        sum += weights[layer][texel];
        if (weights[layer][texel] > weights[heaviest][texel]) {
            heaviest = layer;
        }
    }
    if (sum == kFullTerrainWeight) {
        return;
    }
    if (sum == 0) {
        weights[0][texel] = kFullTerrainWeight;

        return;
    }
    int given = 0;
    for (auto& layer : weights) {
        layer[texel] = static_cast<std::uint8_t>(layer[texel] * kFullTerrainWeight / sum);
        given += layer[texel];
    }
    weights[heaviest][texel] = static_cast<std::uint8_t>(weights[heaviest][texel] + kFullTerrainWeight - given);
}

} // namespace

TerrainEditing::TerrainEditing(EditorSession& session)
    : m_session(session)
{
}

TerrainEditing::~TerrainEditing() = default;

Terrain* TerrainEditing::target() const
{
    if (m_session.playing()) {
        return nullptr;
    }
    Node* node = m_session.selectedNode();
    auto* terrain = node ? node->getComponent<Terrain>() : nullptr;
    if (!terrain || !terrain->activeAndEnabled() || !terrain->terrainData()
        || !isResourceFile(m_session, terrain->data.id)) {
        return nullptr;
    }

    return terrain;
}

std::optional<Vec3> TerrainEditing::pointUnder(const Ray& ray) const
{
    const Terrain* terrain = target();
    if (!terrain) {
        return std::nullopt;
    }
    const auto hit = terrain->raycast(ray.origin, ray.direction, kBrushPickDistance);

    return hit ? std::optional<Vec3>(hit->point) : std::nullopt;
}

std::shared_ptr<const Noise> TerrainEditing::brushNoise()
{
    const auto [data, revision] = m_session.resources().get<NoiseData>(noise);
    if (!data) {
        m_noise = {};

        return nullptr;
    }
    if (m_noise.noise != noise || m_noise.revision != revision) {
        m_noise = {.noise = noise, .revision = revision, .value = std::make_shared<const Noise>(data->settings)};
    }

    return m_noise.value;
}

std::shared_ptr<const TerrainStamp> TerrainEditing::stamp()
{
    if (stampTexture == 0) {
        m_stamp = {};

        return nullptr;
    }
    const auto [texture, revision] = m_session.resources().get<TextureData>(stampTexture);
    if (!texture) {
        return nullptr;
    }
    if (m_stamp.texture != stampTexture || m_stamp.revision != revision) {
        m_stamp = {
            .texture = stampTexture,
            .revision = revision,
            .stamp = makeTerrainStamp(texture->width, texture->height, displayPixels(*texture)),
        };
    }

    return m_stamp.stamp;
}

namespace {

// Ландшафты-файлы сцены, включённые, по одному на ресурс; first - первым.
std::vector<Terrain*> fileTerrains(EditorSession& session, Terrain* first)
{
    std::vector<Terrain*> terrains;
    if (first) {
        terrains.push_back(first);
    }
    for (Terrain* terrain : session.scene().components<Terrain>()) {
        const bool taken = std::ranges::any_of(terrains, [&](const Terrain* other) {
            return other->data.id == terrain->data.id;
        });
        if (!taken && terrain->activeAndEnabled() && terrain->terrainData()
            && isResourceFile(session, terrain->data.id)) {
            terrains.push_back(terrain);
        }
    }

    return terrains;
}

} // namespace

std::vector<Terrain*> TerrainEditing::editableTerrains() const
{
    Terrain* selected = target();

    return selected ? fileTerrains(m_session, selected) : std::vector<Terrain*>{};
}

Terrain* TerrainEditing::terrainOf(const Part& part) const
{
    return m_session.scene().find(ComponentRef<Terrain>{{part.node}, part.terrain});
}

TerrainEditing::Part& TerrainEditing::partOf(Terrain& terrain)
{
    for (Part& part : m_stroke->parts) {
        if (part.resource == terrain.data.id) {
            return part;
        }
    }

    return m_stroke->parts.emplace_back(
        Part{.node = terrain.owner()->id(), .terrain = terrain.id(), .resource = terrain.data.id}
    );
}

TerrainHeightField& TerrainEditing::heightsOf(Part& part, const TerrainData& data)
{
    if (!part.heights) {
        part.heights = terrainHeightField(data);
    }

    return *part.heights;
}

bool TerrainEditing::beginStroke(const Vec3& world)
{
    Terrain* terrain = target();
    if (!terrain) {
        return false;
    }
    m_session.finishEdit();
    const TerrainData& data = *terrain->terrainData();
    const Vec3 local = toTerrain(*terrain, world);
    const std::optional<TerrainSurfacePoint> start = terrainSurfaceAt(data, {local.x, local.z});
    m_stroke = Stroke{
        .flattenHeight = start ? fromTerrain(*terrain, {local.x, start->height, local.z}).y : world.y,
    };
    continueStroke(world, 0.0f);

    return true;
}

void TerrainEditing::remember(Part& part, const TerrainData& data, int map, const TerrainRegion& region)
{
    const std::vector<TerrainMap<const std::uint8_t>> maps = terrainMaps(data);
    forEachTile(maps[static_cast<std::size_t>(map)].side, region, [&](int tile) {
        const std::pair key{map, tile};
        if (!part.before.contains(key)) {
            part.before.emplace(key, terrainTileBytes(maps[static_cast<std::size_t>(map)], tile));
        }
    });
}

void TerrainEditing::pushHeights(Part& part, Terrain& terrain, const TerrainRegion& region)
{
    const TerrainHeightField& field = *part.heights;
    std::vector<float> heights;
    heights.reserve(static_cast<std::size_t>(region.width * region.height));
    for (int z = region.z; z < region.z + region.height; ++z) {
        for (int x = region.x; x < region.x + region.width; ++x) {
            heights.push_back(field.heights[static_cast<std::size_t>(z * field.side + x)]);
        }
    }
    remember(part, *terrain.terrainData(), kHeightsMap, region);
    terrain.setHeights(region, heights);
}

void TerrainEditing::continueStroke(const Vec3& world, float seconds)
{
    if (!m_stroke) {
        return;
    }
    const std::shared_ptr<const TerrainStamp> mask = stamp();
    const std::shared_ptr<const Noise> noiseOfBrush = tool == TerrainTool::Noise ? brushNoise() : nullptr;
    for (Terrain* terrain : editableTerrains()) {
        const TerrainData* data = terrain->terrainData();
        // Радиус кисти - в метрах мира, у ландшафта под масштабом - свой.
        const auto* node = static_cast<const Node3D*>(terrain->owner());
        const float scale = glm::length(Vec3(node->worldMatrix()[0]));
        TerrainBrush local = brush;
        local.radius = brush.radius / std::max(scale, kMinTerrainBrushRadius);
        local.stamp = mask;
        local.noise = noiseOfBrush;
        local.toWorld = node->worldMatrix();
        const Vec3 point = toTerrain(*terrain, world);
        const Vec2 center(point.x, point.z);
        const float reach = local.radius * (mask ? glm::root_two<float>() : 1.0f);
        const float size = data->settings.size;
        if (center.x < -reach || center.y < -reach || center.x > size + reach || center.y > size + reach) {
            continue;
        }
        switch (tool) {
        case TerrainTool::Paint:
            if (const auto edit = paintTerrain(*data, local, center, seconds)) {
                Part& part = partOf(*terrain);
                for (std::size_t layer = 0; layer < data->weights.size(); ++layer) {
                    remember(part, *data, kFirstWeightMap + static_cast<int>(layer), edit->region);
                }
                terrain->setLayerWeights(local.layer, edit->region, edit->weights);
            }
            break;
        case TerrainTool::PaintDetails:
        case TerrainTool::EraseDetails:
            if (const auto
                    edit = paintTerrainDetails(*data, local, center, seconds, tool == TerrainTool::EraseDetails)) {
                const int map = kFirstWeightMap + static_cast<int>(data->weights.size()) + local.detail;
                remember(partOf(*terrain), *data, map, edit->region);
                terrain->setDetailDensity(local.detail, edit->region, edit->densities);
            }
            break;
        case TerrainTool::CutHoles:
        case TerrainTool::FillHoles:
            if (const auto edit = holeTerrain(*data, local, center, tool == TerrainTool::CutHoles)) {
                remember(partOf(*terrain), *data, kHolesMap, edit->region);
                terrain->setHoles(edit->region, edit->holes);
            }
            break;
        default: {
            // Выравнивание - к высоте мира под началом штриха.
            const float target = toTerrain(*terrain, {world.x, m_stroke->flattenHeight, world.z}).y;
            const auto existing = std::ranges::find_if(m_stroke->parts, [&](const Part& part) {
                return part.resource == terrain->data.id && part.heights;
            });
            std::optional<TerrainHeightField> made;
            if (existing == m_stroke->parts.end()) {
                made = terrainHeightField(*data);
            }
            const TerrainHeightField& field = made ? *made : *existing->heights;
            const auto edit = sculptTerrain(field, tool, local, center, seconds, target, ++m_dabs);
            if (!edit) {
                break;
            }
            Part& part = partOf(*terrain);
            if (!part.heights) {
                part.heights = std::move(made);
            }
            const auto index = static_cast<std::size_t>(&part - m_stroke->parts.data());
            applyTerrainHeightEdit(*part.heights, *edit);
            pushHeights(part, *terrain, edit->region);
            stitch(index, edit->region);
            break;
        }
        }
    }
}

void TerrainEditing::stitch(std::size_t index, const TerrainRegion& edited)
{
    // Доля шага, при которой точки двух сеток - одна точка.
    constexpr float kSameSample = 1e-3f;
    Terrain* own = terrainOf(m_stroke->parts[index]);
    if (!own) {
        return;
    }
    const auto heightAt = [&](std::size_t part, int x, int z) -> float& {
        TerrainHeightField& field = *m_stroke->parts[part].heights;

        return field.heights[static_cast<std::size_t>(z * field.side + x)];
    };
    const int side = m_stroke->parts[index].heights->side;
    const float step = m_stroke->parts[index].heights->step;
    const int last = side - 1;
    std::optional<TerrainRegion> ownChanged;
    for (Terrain* other : editableTerrains()) {
        if (other == own || other->data.id == m_stroke->parts[index].resource) {
            continue;
        }
        const TerrainData& theirData = *other->terrainData();
        const float theirSize = theirData.settings.size;
        const float theirStep = theirSize / static_cast<float>(theirData.settings.resolution);
        // Мелкая сетка встаёт на грубую, а не наоборот.
        if (theirStep < step * (1.0f - kSameSample)) {
            continue;
        }
        const bool same = theirStep <= step * (1.0f + kSameSample);
        const float slack = theirStep * kSameSample;
        struct Shared {
            int x;
            int z;
            int theirX;
            int theirZ;
        };
        std::vector<Shared> shared;
        for (int z = edited.z; z < edited.z + edited.height; ++z) {
            for (int x = edited.x; x < edited.x + edited.width; ++x) {
                if (x != 0 && z != 0 && x != last && z != last) {
                    continue;
                }
                float& height = heightAt(index, x, z);
                const Vec3 world = fromTerrain(
                    *own,
                    {static_cast<float>(x) * step, height, static_cast<float>(z) * step}
                );
                const Vec3 theirs = toTerrain(*other, world);
                if (theirs.x < -slack || theirs.z < -slack || theirs.x > theirSize + slack
                    || theirs.z > theirSize + slack) {
                    continue;
                }
                if (!same) {
                    const Vec2 at(std::clamp(theirs.x, 0.0f, theirSize), std::clamp(theirs.z, 0.0f, theirSize));
                    if (const auto surface = terrainSurfaceAt(theirData, at)) {
                        height = toTerrain(*own, fromTerrain(*other, {at.x, surface->height, at.y})).y;
                        growRegion(ownChanged, x, z);
                    }
                    continue;
                }
                const float gx = theirs.x / theirStep;
                const float gz = theirs.z / theirStep;
                const auto theirX = static_cast<int>(std::lround(gx));
                const auto theirZ = static_cast<int>(std::lround(gz));
                if (std::abs(gx - static_cast<float>(theirX)) <= kSameSample
                    && std::abs(gz - static_cast<float>(theirZ)) <= kSameSample) {
                    shared.push_back({x, z, theirX, theirZ});
                }
            }
        }
        if (shared.empty()) {
            continue;
        }
        // Новая часть может сдвинуть остальные в памяти: дальше - по номерам.
        heightsOf(partOf(*other), theirData);
        const auto neighbour = static_cast<std::size_t>(
            std::ranges::find(m_stroke->parts, other->data.id, &Part::resource) - m_stroke->parts.begin()
        );
        std::optional<TerrainRegion> theirChanged;
        for (const Shared& point : shared) {
            float& mine = heightAt(index, point.x, point.z);
            float& theirs = heightAt(neighbour, point.theirX, point.theirZ);
            const Vec3 mineWorld = fromTerrain(
                *own,
                {static_cast<float>(point.x) * step, mine, static_cast<float>(point.z) * step}
            );
            const Vec3 theirWorld = fromTerrain(
                *other,
                {static_cast<float>(point.theirX) * theirStep, theirs, static_cast<float>(point.theirZ) * theirStep}
            );
            if (mineWorld.y == theirWorld.y) {
                continue;
            }
            const float middle = (mineWorld.y + theirWorld.y) * 0.5f;
            mine = toTerrain(*own, {mineWorld.x, middle, mineWorld.z}).y;
            theirs = toTerrain(*other, {theirWorld.x, middle, theirWorld.z}).y;
            growRegion(ownChanged, point.x, point.z);
            growRegion(theirChanged, point.theirX, point.theirZ);
        }
        if (theirChanged) {
            pushHeights(m_stroke->parts[neighbour], *other, *theirChanged);
        }
    }
    if (ownChanged) {
        pushHeights(m_stroke->parts[index], *own, *ownChanged);
    }
}

bool TerrainEditing::endStroke()
{
    if (!m_stroke) {
        return false;
    }
    const Stroke stroke = std::move(*m_stroke);
    m_stroke.reset();
    std::vector<TerrainResourceTiles> changed;
    for (const Part& part : stroke.parts) {
        const Terrain* terrain = terrainOf(part);
        const TerrainData* data = terrain ? terrain->terrainData() : nullptr;
        if (!data) {
            continue;
        }
        const std::vector<TerrainMap<const std::uint8_t>> maps = terrainMaps(*data);
        TerrainResourceTiles tiles{.resource = part.resource};
        for (const auto& [key, before] : part.before) {
            std::vector<std::uint8_t> after = terrainTileBytes(maps[static_cast<std::size_t>(key.first)], key.second);
            if (after != before) {
                tiles.tiles.push_back(
                    {.map = key.first, .tile = key.second, .before = before, .after = std::move(after)}
                );
            }
        }
        if (!tiles.tiles.empty()) {
            changed.push_back(std::move(tiles));
        }
    }
    if (changed.empty()) {
        return false;
    }
    const bool done = m_session.execute(std::make_unique<TerrainStrokeCommand>(std::move(changed)));
    m_session.finishEdit();

    return done;
}

bool TerrainEditing::applyTiles(const TerrainResourceTiles& tiles, bool after)
{
    ResourceCache& cache = m_session.resources();
    const TerrainData* current = cache.find<TerrainData>(tiles.resource);
    if (!current) {
        return false;
    }
    TerrainData data = *current;
    const std::vector<TerrainMap<std::uint8_t>> maps = terrainMaps(data);
    for (const TerrainTileBytes& tile : tiles.tiles) {
        if (static_cast<std::size_t>(tile.map) < maps.size()) {
            setTerrainTileBytes(maps[static_cast<std::size_t>(tile.map)], tile.tile, after ? tile.after : tile.before);
        }
    }

    return write(tiles.resource, data) && cache.replace(tiles.resource, std::move(data));
}

namespace {

// Включённые меши в выделенных ветках, кроме ландшафтов; visit(узел, меш).
template <typename Visit>
void forEachSelectedMesh(EditorSession& session, Visit&& visit)
{
    Scene& scene = session.scene();
    ResourceCache& resources = session.resources();
    for (const MeshRenderer* renderer : scene.components<MeshRenderer>()) {
        const Node* owner = renderer->owner();
        if (!renderer->activeAndEnabled() || owner->getComponent<Terrain>()) {
            continue;
        }
        const bool selected = std::ranges::any_of(session.selection().nodes(), [&](NodeId id) {
            const Node* root = scene.find(id);
            return root && isInBranch(*root, *owner);
        });
        const auto* node = dynamic_cast<const Node3D*>(owner);
        const MeshData* mesh = selected ? resources.find<MeshData>(renderer->drawnMesh().id) : nullptr;
        if (node && mesh) {
            visit(*node, *mesh);
        }
    }
}

} // namespace

bool TerrainEditing::selectionHasMeshes() const
{
    bool found = false;
    forEachSelectedMesh(m_session, [&](const Node3D&, const MeshData&) {
        found = true;
    });

    return found;
}

bool TerrainEditing::holesByMeshes(bool cut)
{
    if (m_session.playing() || m_stroke) {
        return false;
    }
    std::vector<Vec3> world;
    forEachSelectedMesh(m_session, [&](const Node3D& node, const MeshData& mesh) {
        const Mat4& matrix = node.worldMatrix();
        for (const std::uint32_t index : mesh.indices) {
            world.emplace_back(matrix * Vec4(mesh.vertices[index].position, 1.0f));
        }
    });
    if (world.empty()) {
        return false;
    }
    m_session.finishEdit();
    m_stroke = Stroke{};
    const std::vector<Terrain*> terrains = fileTerrains(m_session, nullptr);
    std::vector<Vec3> local(world.size());
    for (Terrain* terrain : terrains) {
        std::ranges::transform(world, local.begin(), [&](const Vec3& point) {
            return toTerrain(*terrain, point);
        });
        const TerrainData& data = *terrain->terrainData();
        const auto* node = static_cast<const Node3D*>(terrain->owner());
        const float scale = glm::length(Vec3(node->worldMatrix()[0]));
        if (const auto edit = meshHoleTerrain(data, local, holeMargin / std::max(scale, kMinTerrainBrushRadius), cut)) {
            remember(partOf(*terrain), data, kHolesMap, edit->region);
            terrain->setHoles(edit->region, edit->holes);
        }
    }

    return endStroke();
}

bool TerrainEditing::replaceData(ResourceId id, const TerrainData& data)
{
    const TerrainData* current = m_session.resources().find<TerrainData>(id);
    if (!current) {
        return false;
    }
    TerrainResourceTiles tiles = changedTiles(id, *current, data);
    if (tiles.tiles.empty()) {
        return true;
    }
    std::vector<TerrainResourceTiles> changed;
    changed.push_back(std::move(tiles));
    m_session.finishEdit();
    const bool done = m_session.execute(std::make_unique<TerrainStrokeCommand>(std::move(changed)));
    m_session.finishEdit();

    return done;
}

bool TerrainEditing::importHeights(ResourceId id, const std::filesystem::path& file, std::string& error)
{
    const TerrainData* current = m_session.resources().find<TerrainData>(id);
    if (!current || !isResourceFile(m_session, id) || m_session.playing()) {
        error = "the terrain is not a project file";

        return false;
    }
    const std::optional<HeightImage> image = readHeightImage(file, error);
    if (!image) {
        return false;
    }
    TerrainData data = *current;
    if (!applyTerrainHeightImage(data, *image)) {
        error = "the height map is empty";

        return false;
    }

    return replaceData(id, data);
}

bool TerrainEditing::exportHeights(ResourceId id, const std::filesystem::path& file, std::string& error)
{
    const TerrainData* data = m_session.resources().find<TerrainData>(id);
    if (!data || !writeHeightImage(file, terrainHeightImage(*data))) {
        error = std::format("'{}' is not written", toUtf8(file));

        return false;
    }

    return true;
}

bool TerrainEditing::importWeights(ResourceId id, int layer, const std::filesystem::path& file, std::string& error)
{
    const TerrainData* current = m_session.resources().find<TerrainData>(id);
    if (!current || !isResourceFile(m_session, id) || m_session.playing()) {
        error = "the terrain is not a project file";

        return false;
    }
    const std::optional<WeightImage> image = readWeightImage(file, error);
    if (!image) {
        return false;
    }
    TerrainData data = *current;
    if (!applyTerrainWeightImage(data, layer, *image)) {
        error = "the terrain has no such layer or the map is empty";

        return false;
    }

    return replaceData(id, data);
}

bool TerrainEditing::exportWeights(ResourceId id, int layer, const std::filesystem::path& file, std::string& error)
{
    const TerrainData* data = m_session.resources().find<TerrainData>(id);
    const WeightImage image = data ? terrainWeightImage(*data, layer) : WeightImage{};
    if (image.values.empty() || !writeWeightImage(file, image)) {
        error = std::format("'{}' is not written", toUtf8(file));

        return false;
    }

    return true;
}

bool TerrainEditing::changeSettings(ResourceId id, const TerrainSettings& settings)
{
    ResourceCache& cache = m_session.resources();
    const TerrainData* current = cache.find<TerrainData>(id);
    if (!current || !isResourceFile(m_session, id) || current->settings == settings) {
        return false;
    }
    TerrainData data = *current;
    std::string error;
    if (!resizeTerrain(data, settings, error)) {
        log::warn("Terrain: {}", error);

        return false;
    }

    return write(id, data) && cache.replace(id, std::move(data));
}

bool TerrainEditing::write(ResourceId id, const TerrainData& data)
{
    const auto& project = m_session.project();
    const auto path = project ? project->resources().path(id) : std::nullopt;
    if (!path) {
        return false;
    }
    std::unique_ptr<TerrainFileWriter>& writer = m_writers[id];
    if (!writer) {
        writer = std::make_unique<TerrainFileWriter>();
    }
    if (!writer->write(project->directory() / *path, data)) {
        log::error("Terrain '{}' is not written", toGenericUtf8(*path));

        return false;
    }

    return true;
}

namespace {

// Чья карта плотности переходит к каждому новому виду мелочи: вид с тем
// же мешем и материалом, иначе вид на том же месте списка, если его карта
// ещё никому не досталась; -1 - карта новая, пустая.
std::vector<int> detailSources(const std::vector<TerrainDetail>& old, const std::vector<TerrainDetail>& fresh)
{
    std::vector<int> sources(fresh.size(), -1);
    std::vector<bool> taken(old.size(), false);
    for (std::size_t kind = 0; kind < fresh.size(); ++kind) {
        for (std::size_t from = 0; from < old.size(); ++from) {
            if (!taken[from] && old[from].mesh == fresh[kind].mesh && old[from].material == fresh[kind].material) {
                sources[kind] = static_cast<int>(from);
                taken[from] = true;
                break;
            }
        }
    }
    for (std::size_t kind = 0; kind < fresh.size(); ++kind) {
        if (sources[kind] < 0 && kind < old.size() && !taken[kind]) {
            sources[kind] = static_cast<int>(kind);
            taken[kind] = true;
        }
    }

    return sources;
}

} // namespace

void resampleDensities(const TerrainData& old, TerrainData& data)
{
    const int texels = data.settings.detailResolution;
    const int oldTexels = old.settings.detailResolution;
    const std::vector<int> sources = detailSources(old.settings.details, data.settings.details);
    data.densities.assign(
        data.settings.details.size(),
        std::vector<std::uint8_t>(static_cast<std::size_t>(texels * texels), 0)
    );
    for (std::size_t kind = 0; kind < sources.size(); ++kind) {
        if (sources[kind] < 0 || static_cast<std::size_t>(sources[kind]) >= old.densities.size()) {
            continue;
        }
        const std::vector<std::uint8_t>& from = old.densities[static_cast<std::size_t>(sources[kind])];
        for (int z = 0; z < texels; ++z) {
            const int oldZ = std::min(z * oldTexels / texels, oldTexels - 1);
            for (int x = 0; x < texels; ++x) {
                const int oldX = std::min(x * oldTexels / texels, oldTexels - 1);
                data.densities[kind][static_cast<std::size_t>(z * texels + x)] = from[static_cast<std::size_t>(
                    oldZ * oldTexels + oldX
                )];
            }
        }
    }
}

bool resizeTerrain(TerrainData& data, const TerrainSettings& settings, std::string& error)
{
    if (!validTerrainSettings(settings, error)) {
        return false;
    }
    const TerrainData old = data;
    data.settings = settings;
    const int samples = terrainSamples(settings);
    const int oldSamples = terrainSamples(old.settings);
    const float cells = static_cast<float>(settings.resolution);
    data.heights.resize(static_cast<std::size_t>(samples * samples));
    data.holes.resize(static_cast<std::size_t>(samples * samples));
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            const float u = static_cast<float>(x) / cells;
            const float v = static_cast<float>(z) / cells;
            const auto index = static_cast<std::size_t>(z * samples + x);
            data.heights[index] = terrainHeightValue(settings, heightAtShare(old, u, v));
            const auto nearest = [&](float share) {
                return std::clamp(
                    static_cast<int>(std::round(share * static_cast<float>(old.settings.resolution))),
                    0,
                    oldSamples - 1
                );
            };
            data.holes[index] = old.holes[static_cast<std::size_t>(nearest(v) * oldSamples + nearest(u))];
        }
    }
    const int texels = settings.weightResolution;
    const int oldTexels = old.settings.weightResolution;
    const std::vector<int> sources = layerSources(old.settings.layers, settings.layers);
    data.weights.assign(
        settings.layers.size(),
        std::vector<std::uint8_t>(static_cast<std::size_t>(texels * texels), 0)
    );
    for (std::size_t layer = 0; layer < sources.size(); ++layer) {
        if (sources[layer] < 0) {
            continue;
        }
        const std::vector<std::uint8_t>& from = old.weights[static_cast<std::size_t>(sources[layer])];
        for (int z = 0; z < texels; ++z) {
            const int oldZ = std::min(z * oldTexels / texels, oldTexels - 1);
            for (int x = 0; x < texels; ++x) {
                const int oldX = std::min(x * oldTexels / texels, oldTexels - 1);
                data.weights[layer][static_cast<std::size_t>(z * texels + x)] = from[static_cast<std::size_t>(
                    oldZ * oldTexels + oldX
                )];
            }
        }
    }
    if (!data.weights.empty()) {
        for (std::size_t texel = 0; texel < static_cast<std::size_t>(texels * texels); ++texel) {
            normalizeTexel(data.weights, texel);
        }
    }
    resampleDensities(old, data);

    return true;
}

Node3D* createTerrain(EditorSession& session, const SnapSettings& snap)
{
    auto& project = session.project();
    if (!project || session.playing()) {
        return nullptr;
    }
    const std::filesystem::path scene = session.scenePath();
    const std::filesystem::path folder = scene.empty() ? std::filesystem::path{} : scene.parent_path();
    const TerrainSettings settings;
    std::optional<std::filesystem::path> created;
    // Terrain, Terrain 2, Terrain 3... - первое свободное имя.
    constexpr int kMaxNameTries = 100;
    for (int number = 1; number <= kMaxNameTries && !created; ++number) {
        const std::string name = number == 1 ? std::string(Terrain::staticTypeName())
                                             : std::string(Terrain::staticTypeName()) + " " + std::to_string(number);
        created = ProjectFiles(*project).createTerrain(folder, name, makeTerrain(settings));
    }
    const ResourceId id = created ? project->resources().id(*created) : 0;
    if (id == 0) {
        return nullptr;
    }
    Scene& current = session.scene();
    current.updateTransforms();
    auto node = std::make_unique<Node3D>();
    node->setName(std::string(Terrain::staticTypeName()));
    node->addComponent<Terrain>().data = {id};
    node->addComponent<TerrainCollider>();
    // Узел - угол ландшафта: середина встаёт в точку под взглядом.
    const Vec3 half(settings.size * 0.5f, 0.0f, settings.size * 0.5f);
    const Vec3 point = dropPoint(current, session.viewRay(), snap) - half;
    const auto* parent = dynamic_cast<const Node3D*>(current.root());
    node->transform().setPosition(parent ? parent->toLocal(point) : point);

    return dynamic_cast<Node3D*>(session.editing().addBranch(std::move(node), nullptr));
}

} // namespace yqlora::editor
