#include "yqlora/editor/TerrainEditing.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/Command.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ProjectFiles.hpp"
#include "yqlora/editor/ResourceInspection.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/import/TerrainFileWriter.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainCollider.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainEditing.hpp"
#include "yqlora/terrain/TerrainSurface.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace yqlora::editor {

namespace {

// Номера карт по terrainMaps: высоты, дыры, затем веса по слоям.
constexpr int kHeightsMap = 0;
constexpr int kHolesMap = 1;
constexpr int kFirstWeightMap = 2;

// Далеко ли ищет кисть землю под курсором, метры.
constexpr float kBrushPickDistance = 20000.0f;

// Штрих кисти: плитки ресурса до и после.
class TerrainStrokeCommand final : public Command {
public:
    TerrainStrokeCommand(ResourceId resource, std::vector<TerrainTileBytes> tiles)
        : m_resource(resource)
        , m_tiles(std::move(tiles))
    {
    }

    bool apply(EditorSession& session) override
    {
        return session.terrainEditing().applyTiles(m_resource, m_tiles, true);
    }

    void revert(EditorSession& session) override
    {
        session.terrainEditing().applyTiles(m_resource, m_tiles, false);
    }

    // Ресурс, а не сцена: отмена работает и после Stop.
    bool changesScene() const override
    {
        return false;
    }

private:
    ResourceId m_resource;
    std::vector<TerrainTileBytes> m_tiles;
};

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

Vec2 TerrainEditing::toLocal(const Terrain& terrain, const Vec3& world) const
{
    const auto* node = static_cast<const Node3D*>(terrain.owner());
    const Vec4 local = glm::inverse(node->worldMatrix()) * Vec4(world, 1.0f);

    return {local.x, local.z};
}

bool TerrainEditing::beginStroke(const Vec3& world)
{
    Terrain* terrain = target();
    if (!terrain) {
        return false;
    }
    m_session.finishEdit();
    const TerrainData& data = *terrain->terrainData();
    const std::optional<TerrainSurfacePoint> start = terrainSurfaceAt(data, toLocal(*terrain, world));
    m_stroke = Stroke{
        .node = terrain->owner()->id(),
        .terrain = terrain->id(),
        .resource = terrain->data.id,
        .flattenHeight = start ? start->height : 0.0f,
        .before = {},
    };
    continueStroke(world, 0.0f);

    return true;
}

void TerrainEditing::remember(const TerrainData& data, int map, const TerrainRegion& region)
{
    const std::vector<TerrainMap<const std::uint8_t>> maps = terrainMaps(data);
    forEachTile(maps[static_cast<std::size_t>(map)].side, region, [&](int tile) {
        const std::pair key{map, tile};
        if (!m_stroke->before.contains(key)) {
            m_stroke->before.emplace(key, terrainTileBytes(maps[static_cast<std::size_t>(map)], tile));
        }
    });
}

void TerrainEditing::continueStroke(const Vec3& world, float seconds)
{
    if (!m_stroke) {
        return;
    }
    auto* terrain = m_session.scene().find(ComponentRef<Terrain>{{m_stroke->node}, m_stroke->terrain});
    const TerrainData* data = terrain ? terrain->terrainData() : nullptr;
    if (!data) {
        return;
    }
    // Радиус кисти - в метрах мира, у ландшафта под масштабом - свой.
    const auto* node = static_cast<const Node3D*>(terrain->owner());
    const float scale = glm::length(Vec3(node->worldMatrix()[0]));
    TerrainBrush local = brush;
    local.radius = brush.radius / std::max(scale, kMinTerrainBrushRadius);
    local.stamp = stamp();
    const Vec2 center = toLocal(*terrain, world);
    switch (tool) {
    case TerrainTool::Paint:
        if (const auto edit = paintTerrain(*data, local, center, seconds)) {
            for (std::size_t layer = 0; layer < data->weights.size(); ++layer) {
                remember(*data, kFirstWeightMap + static_cast<int>(layer), edit->region);
            }
            terrain->setLayerWeights(local.layer, edit->region, edit->weights);
        }
        break;
    case TerrainTool::CutHoles:
    case TerrainTool::FillHoles:
        if (const auto edit = holeTerrain(*data, local, center, tool == TerrainTool::CutHoles)) {
            remember(*data, kHolesMap, edit->region);
            terrain->setHoles(edit->region, edit->holes);
        }
        break;
    default: {
        if (!m_stroke->heights) {
            m_stroke->heights = terrainHeightField(*data);
        }
        const auto
            edit = sculptTerrain(*m_stroke->heights, tool, local, center, seconds, m_stroke->flattenHeight, ++m_dabs);
        if (edit) {
            remember(*data, kHeightsMap, edit->region);
            applyTerrainHeightEdit(*m_stroke->heights, *edit);
            terrain->setHeights(edit->region, edit->heights);
        }
        break;
    }
    }
}

bool TerrainEditing::endStroke()
{
    if (!m_stroke) {
        return false;
    }
    const Stroke stroke = std::move(*m_stroke);
    m_stroke.reset();
    const auto* terrain = m_session.scene().find(ComponentRef<Terrain>{{stroke.node}, stroke.terrain});
    const TerrainData* data = terrain ? terrain->terrainData() : nullptr;
    if (!data || stroke.before.empty()) {
        return false;
    }
    const std::vector<TerrainMap<const std::uint8_t>> maps = terrainMaps(*data);
    std::vector<TerrainTileBytes> tiles;
    for (const auto& [key, before] : stroke.before) {
        std::vector<std::uint8_t> after = terrainTileBytes(maps[static_cast<std::size_t>(key.first)], key.second);
        if (after != before) {
            tiles.push_back({.map = key.first, .tile = key.second, .before = before, .after = std::move(after)});
        }
    }
    if (tiles.empty()) {
        return false;
    }
    const bool done = m_session.execute(std::make_unique<TerrainStrokeCommand>(stroke.resource, std::move(tiles)));
    m_session.finishEdit();

    return done;
}

bool TerrainEditing::applyTiles(ResourceId id, const std::vector<TerrainTileBytes>& tiles, bool after)
{
    ResourceCache& cache = m_session.resources();
    const TerrainData* current = cache.find<TerrainData>(id);
    if (!current) {
        return false;
    }
    TerrainData data = *current;
    const std::vector<TerrainMap<std::uint8_t>> maps = terrainMaps(data);
    for (const TerrainTileBytes& tile : tiles) {
        if (static_cast<std::size_t>(tile.map) < maps.size()) {
            setTerrainTileBytes(maps[static_cast<std::size_t>(tile.map)], tile.tile, after ? tile.after : tile.before);
        }
    }

    return write(id, data) && cache.replace(id, std::move(data));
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
