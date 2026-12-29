#include "yqlora/terrain/TerrainDetails.hpp"

#include "yqlora/core/WorkerPool.hpp"
#include "yqlora/scene/ObjectId.hpp"
#include "yqlora/terrain/TerrainEditing.hpp"
#include "yqlora/terrain/TerrainSurface.hpp"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <limits>
#include <mutex>
#include <utility>

namespace yqlora {

namespace {

// Ячеек, которые заказываются за один update: сначала ближние, остальные -
// в следующих кадрах, чтобы очередь рабочего потока не росла лавиной.
constexpr std::size_t kMaxRequestsPerUpdate = 64;
// Короче этого наклон к нормали не считается.
constexpr float kMinTilt = 1e-4f;

// Случайные числа ячейки: splitmix64 от зерна, каждое следующее - своё.
class CellRandom {
public:
    explicit CellRandom(std::uint64_t seed)
        : m_state(seed)
    {
    }

    std::uint64_t next()
    {
        std::uint64_t z = (m_state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;

        return z ^ (z >> 31);
    }

    // 0..1 без единицы.
    float unit()
    {
        constexpr int kMantissaBits = 24;

        return static_cast<float>(next() >> (64 - kMantissaBits)) / static_cast<float>(1u << kMantissaBits);
    }

private:
    std::uint64_t m_state;
};

std::uint64_t cellSeed(const DetailCellKey& key)
{
    std::uint64_t seed = static_cast<std::uint32_t>(key.kind);
    seed = deriveId(seed, static_cast<std::uint32_t>(key.x));

    return deriveId(seed, static_cast<std::uint32_t>(key.z));
}

// Отрезок ячейки по оси в осях ландшафта, обрезанный по его стороне.
std::pair<float, float> cellSpan(int cell, float size)
{
    const float from = static_cast<float>(cell) * kDetailCell;

    return {std::max(from, 0.0f), std::min(from + kDetailCell, size)};
}

// Начало окна из count клеток с first, сдвинутого внутрь [0, limit].
int windowStart(int first, int count, int limit)
{
    return std::clamp(first, 0, std::max(limit - count, 0));
}

// Область карты плотности (тексели с шагом step и сторона side) под
// отрезком [from, to).
std::pair<int, int> texelSpan(float from, float to, float step, int side)
{
    const int first = std::clamp(static_cast<int>(std::floor(from / step)), 0, side - 1);
    const int last = std::clamp(static_cast<int>(std::ceil(to / step)) - 1, first, side - 1);

    return {first, last};
}

Quat tiltTo(const Vec3& up)
{
    const Vec3 axis = glm::cross(Vec3(0.0f, 1.0f, 0.0f), up);
    const float length = glm::length(axis);
    if (length < kMinTilt) {
        return Quat(1.0f, 0.0f, 0.0f, 0.0f);
    }

    return glm::angleAxis(std::asin(std::min(length, 1.0f)), axis / length);
}

} // namespace

std::optional<DetailCellInput> detailCellInput(const TerrainData& data, const DetailCellKey& key)
{
    const TerrainSettings& settings = data.settings;
    if (key.kind < 0 || static_cast<std::size_t>(key.kind) >= settings.details.size()
        || static_cast<std::size_t>(key.kind) >= data.densities.size()) {
        return std::nullopt;
    }
    const auto [x0, x1] = cellSpan(key.x, settings.size);
    const auto [z0, z1] = cellSpan(key.z, settings.size);
    if (x1 <= x0 || z1 <= z0) {
        return std::nullopt;
    }

    DetailCellInput input;
    input.key = key;
    input.kind = settings.details[static_cast<std::size_t>(key.kind)];
    input.terrainSize = settings.size;
    // Кусок сетки высот: квадрат клеток, накрывающий ячейку.
    const int resolution = settings.resolution;
    const float step = settings.size / static_cast<float>(resolution);
    const int firstX = static_cast<int>(std::floor(x0 / step));
    const int firstZ = static_cast<int>(std::floor(z0 / step));
    const int cells = std::min(
        resolution,
        std::max(static_cast<int>(std::ceil(x1 / step)) - firstX, static_cast<int>(std::ceil(z1 / step)) - firstZ)
    );
    const int startX = windowStart(firstX, cells, resolution);
    const int startZ = windowStart(firstZ, cells, resolution);
    const int samples = terrainSamples(settings);
    TerrainSettings ground = settings;
    ground.resolution = cells;
    ground.size = static_cast<float>(cells) * step;
    ground.layers.clear();
    ground.details.clear();
    input.ground.settings = ground;
    for (int z = startZ; z <= startZ + cells; ++z) {
        for (int x = startX; x <= startX + cells; ++x) {
            const auto index = static_cast<std::size_t>(z * samples + x);
            input.ground.heights.push_back(data.heights[index]);
            input.ground.holes.push_back(data.holes[index]);
        }
    }
    input.origin = Vec2(static_cast<float>(startX) * step, static_cast<float>(startZ) * step);

    // Тексели плотности под ячейкой.
    const int side = settings.detailResolution;
    input.densityStep = settings.size / static_cast<float>(side);
    const auto [fromX, toX] = texelSpan(x0, x1, input.densityStep, side);
    const auto [fromZ, toZ] = texelSpan(z0, z1, input.densityStep, side);
    input.densityWidth = toX - fromX + 1;
    input.densityHeight = toZ - fromZ + 1;
    input.densityOrigin = Vec2(static_cast<float>(fromX), static_cast<float>(fromZ)) * input.densityStep;
    const std::vector<std::uint8_t>& density = data.densities[static_cast<std::size_t>(key.kind)];
    for (int z = fromZ; z <= toZ; ++z) {
        for (int x = fromX; x <= toX; ++x) {
            input.density.push_back(density[static_cast<std::size_t>(z * side + x)]);
        }
    }

    return input;
}

std::vector<MeshInstance> fillDetailCell(const DetailCellInput& input)
{
    const TerrainDetail& kind = input.kind;
    const auto [x0, x1] = cellSpan(input.key.x, input.terrainSize);
    const auto [z0, z1] = cellSpan(input.key.z, input.terrainSize);
    CellRandom random(cellSeed(input.key));
    const float expected = kind.density * (x1 - x0) * (z1 - z0);
    const auto whole = static_cast<int>(std::floor(expected));
    const int candidates = whole + (random.unit() < expected - static_cast<float>(whole) ? 1 : 0);

    std::vector<MeshInstance> instances;
    for (int i = 0; i < candidates; ++i) {
        // Все числа кандидата берутся всегда: соседние кандидаты не
        // сдвигаются, когда этот отброшен.
        const Vec2 point(glm::mix(x0, x1, random.unit()), glm::mix(z0, z1, random.unit()));
        const float keep = random.unit();
        const float yaw = random.unit() * glm::two_pi<float>();
        const float width = glm::mix(kind.width.x, kind.width.y, random.unit());
        const float height = glm::mix(kind.height.x, kind.height.y, random.unit());
        const Vec3 tint = glm::mix(kind.tintFrom, kind.tintTo, random.unit());

        const Vec2 texel = glm::floor((point - input.densityOrigin) / input.densityStep);
        const int tx = std::clamp(static_cast<int>(texel.x), 0, input.densityWidth - 1);
        const int tz = std::clamp(static_cast<int>(texel.y), 0, input.densityHeight - 1);
        const float density = static_cast<float>(input.density[static_cast<std::size_t>(tz * input.densityWidth + tx)])
                              / static_cast<float>(kFullTerrainDensity);
        if (keep >= density) {
            continue;
        }
        const Vec2 local = point - input.origin;
        const std::optional<TerrainSurfacePoint> surface = terrainSurfaceAt(input.ground, local);
        if (!surface || terrainHoleAt(input.ground, local)) {
            continue;
        }
        const Vec3 up = glm::normalize(glm::mix(Vec3(0.0f, 1.0f, 0.0f), surface->normal, kind.alignToNormal));
        const Quat turn = tiltTo(up) * glm::angleAxis(yaw, Vec3(0.0f, 1.0f, 0.0f));
        const Mat4 matrix = glm::translate(Mat4(1.0f), Vec3(point.x, surface->height, point.y)) * glm::mat4_cast(turn)
                            * glm::scale(Mat4(1.0f), Vec3(width, height, width));
        instances.push_back(meshInstance(matrix, tint));
    }

    return instances;
}

// Ответы рабочего потока: ячейка, номер заказа и экземпляры.
struct TerrainDetailCells::Shared {
    struct Result {
        DetailCellKey key;
        std::uint64_t request = 0;
        std::vector<MeshInstance> instances;
    };

    mutable std::mutex mutex;
    std::condition_variable done;
    std::vector<Result> results;
    std::size_t running = 0;
};

TerrainDetailCells::TerrainDetailCells()
    : m_shared(std::make_shared<Shared>())
    , m_idBase(newObjectId())
{
}

TerrainDetailCells::~TerrainDetailCells() = default;

std::size_t TerrainDetailCells::pending() const
{
    return m_requested.size();
}

void TerrainDetailCells::request(const TerrainData& data, const DetailCellKey& key, WorkerPool& workers)
{
    std::optional<DetailCellInput> input = detailCellInput(data, key);
    if (!input) {
        return;
    }
    const std::uint64_t number = ++m_nextRequest;
    m_requested[key] = number;
    {
        const std::lock_guard lock(m_shared->mutex);
        ++m_shared->running;
    }
    workers.post([shared = m_shared, input = std::move(*input), number]() {
        std::vector<MeshInstance> instances = fillDetailCell(input);
        const std::lock_guard lock(shared->mutex);
        shared->results.push_back({input.key, number, std::move(instances)});
        --shared->running;
        shared->done.notify_all();
    });
}

void TerrainDetailCells::collect()
{
    std::vector<Shared::Result> results;
    {
        const std::lock_guard lock(m_shared->mutex);
        results.swap(m_shared->results);
    }
    for (Shared::Result& result : results) {
        const auto it = m_requested.find(result.key);
        if (it == m_requested.end() || it->second != result.request) {
            continue;
        }
        m_requested.erase(it);
        Cell cell{
            .instances = std::move(result.instances),
            .id = deriveId(m_idBase, cellSeed(result.key)),
            .revision = result.request,
        };
        if (!cell.instances.empty()) {
            Vec3 low(std::numeric_limits<float>::max());
            Vec3 high(std::numeric_limits<float>::lowest());
            for (const MeshInstance& instance : cell.instances) {
                const Vec3 at(instance.rows[0].w, instance.rows[1].w, instance.rows[2].w);
                low = glm::min(low, at);
                high = glm::max(high, at);
            }
            cell.bounds = {low, high};
        }
        m_cells[result.key] = std::move(cell);
    }
}

void TerrainDetailCells::finish()
{
    {
        std::unique_lock lock(m_shared->mutex);
        m_shared->done.wait(lock, [&] {
            return m_shared->running == 0;
        });
    }
    collect();
}

void TerrainDetailCells::update(
    const TerrainData& data,
    std::uint64_t dataRevision,
    const TerrainEditLog* edits,
    const Vec3& camera,
    WorkerPool& workers
)
{
    collect();
    const TerrainSettings& settings = data.settings;
    const std::uint64_t editRevision = edits ? edits->revision() : 0;
    if (dataRevision != m_dataRevision) {
        m_cells.clear();
        m_requested.clear();
        m_dataRevision = dataRevision;
        m_editRevision = editRevision;
    }

    // Правки карт: задетые ячейки строятся заново, старые видны до ответа.
    std::vector<DetailCellKey> stale;
    if (editRevision != m_editRevision) {
        const std::optional<std::vector<TerrainEdit>> changed = edits ? edits->since(m_editRevision) : std::nullopt;
        if (!changed) {
            m_cells.clear();
            m_requested.clear();
        } else {
            for (const TerrainEdit& edit : *changed) {
                if (edit.map == TerrainMapKind::Weights) {
                    continue;
                }
                const int side = edit.map == TerrainMapKind::Details ? settings.detailResolution : settings.resolution;
                const float step = settings.size / static_cast<float>(side);
                // Отсчёт высот задевает клетки по обе стороны.
                const float margin = edit.map == TerrainMapKind::Details ? 0.0f : step;
                const Vec2 low = Vec2(static_cast<float>(edit.region.x), static_cast<float>(edit.region.z)) * step
                                 - margin;
                const Vec2 high = Vec2(
                                      static_cast<float>(edit.region.x + edit.region.width),
                                      static_cast<float>(edit.region.z + edit.region.height)
                                  ) * step
                                  + margin;
                for (const auto& [key, cell] : m_cells) {
                    const Vec2 from = Vec2(static_cast<float>(key.x), static_cast<float>(key.z)) * kDetailCell;
                    const Vec2 to = from + kDetailCell;
                    if (from.x < high.x && to.x > low.x && from.y < high.y && to.y > low.y) {
                        stale.push_back(key);
                    }
                }
            }
        }
        m_editRevision = editRevision;
    }

    // Какие ячейки нужны: у каждого вида - те, что ближе конца его исчезания.
    struct Wanted {
        DetailCellKey key;
        float distance = 0.0f;
    };
    std::vector<Wanted> wanted;
    const Vec2 eye(camera.x, camera.z);
    const int cellsPerSide = static_cast<int>(std::ceil(settings.size / kDetailCell));
    for (std::size_t kind = 0; kind < settings.details.size(); ++kind) {
        const float reach = settings.details[kind].fadeEnd;
        if (reach <= 0.0f || settings.details[kind].density <= 0.0f) {
            continue;
        }
        const int fromX = std::max(0, static_cast<int>(std::floor((eye.x - reach) / kDetailCell)));
        const int toX = std::min(cellsPerSide - 1, static_cast<int>(std::floor((eye.x + reach) / kDetailCell)));
        const int fromZ = std::max(0, static_cast<int>(std::floor((eye.y - reach) / kDetailCell)));
        const int toZ = std::min(cellsPerSide - 1, static_cast<int>(std::floor((eye.y + reach) / kDetailCell)));
        for (int z = fromZ; z <= toZ; ++z) {
            for (int x = fromX; x <= toX; ++x) {
                const Vec2 from = Vec2(static_cast<float>(x), static_cast<float>(z)) * kDetailCell;
                const Vec2 nearest = glm::clamp(eye, from, from + kDetailCell);
                const float distance = glm::length(nearest - eye);
                if (distance <= reach) {
                    wanted.push_back({{static_cast<int>(kind), x, z}, distance});
                }
            }
        }
    }
    std::ranges::sort(wanted, {}, &Wanted::key);
    const auto isWanted = [&](const DetailCellKey& key) {
        return std::ranges::binary_search(wanted, key, {}, &Wanted::key);
    };
    std::erase_if(m_cells, [&](const auto& entry) {
        return !isWanted(entry.first);
    });
    std::erase_if(m_requested, [&](const auto& entry) {
        return !isWanted(entry.first);
    });

    for (const DetailCellKey& key : stale) {
        if (isWanted(key)) {
            request(data, key, workers);
        }
    }
    std::ranges::sort(wanted, {}, &Wanted::distance);
    std::size_t requested = 0;
    for (const Wanted& each : wanted) {
        if (requested == kMaxRequestsPerUpdate) {
            break;
        }
        if (!m_cells.contains(each.key) && !m_requested.contains(each.key)) {
            request(data, each.key, workers);
            ++requested;
        }
    }
}

} // namespace yqlora
