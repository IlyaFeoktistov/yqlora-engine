#include "yqlora/editor/TerrainErosion.hpp"

#include "yqlora/math/Math.hpp"
#include "yqlora/math/Random.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace yqlora::editor {

namespace {

// Какую долю наибольшего лишнего перепада отсчёт отдаёт за шаг при силе 1:
// больше половины - соседи меняются местами и склон дрожит.
constexpr float kThermalShare = 0.5f;

// Постоянные капли по Beyer, в клетках сетки (высоты делятся на шаг, так
// что уклон - настоящий, а картина не зависит от размера клетки).
constexpr float kInertia = 0.05f;
constexpr float kCapacity = 4.0f;
constexpr float kMinSlope = 0.01f;
constexpr float kDeposition = 0.3f;
constexpr float kErosion = 0.3f;
// Испарение и срок жизни больше, чем у Beyer (0.01 и 30): капля почти
// высыхает и успевает оставить груз по пути, а не высыпать его горкой в
// конце - иначе склоны покрываются кочками и ямками.
constexpr float kEvaporation = 0.05f;
constexpr float kGravity = 4.0f;
constexpr float kInitialSpeed = 1.0f;
constexpr float kInitialWater = 1.0f;
constexpr int kMaxLifetime = 64;
// Радиус подмыва вокруг капли, клетки: земля срывается не из одной точки,
// иначе капли роют колодцы.
constexpr int kErosionRadius = 3;
constexpr float kStill = 1e-6f;

struct Neighbour {
    int dx;
    int dz;
    float distance; // в шагах сетки
};

const std::array<Neighbour, 8>& neighbours()
{
    static const float kDiagonal = std::sqrt(2.0f);
    static const std::array<Neighbour, 8> kNeighbours{{
        {-1, -1, kDiagonal},
        {0, -1, 1.0f},
        {1, -1, kDiagonal},
        {-1, 0, 1.0f},
        {1, 0, 1.0f},
        {-1, 1, kDiagonal},
        {0, 1, 1.0f},
        {1, 1, kDiagonal},
    }};

    return kNeighbours;
}

// Высоты сетки в клетках и запись в них - для капель.
class DropletGrid {
public:
    explicit DropletGrid(ErosionGrid& grid)
        : m_grid(grid)
    {
        for (float& height : m_grid.heights) {
            height /= m_grid.step;
        }
    }

    ~DropletGrid()
    {
        for (float& height : m_grid.heights) {
            height *= m_grid.step;
        }
    }

    DropletGrid(const DropletGrid&) = delete;
    DropletGrid& operator=(const DropletGrid&) = delete;

    // Капля внутри: у неё есть клетка из четырёх отсчётов.
    bool inside(const Vec2& position) const
    {
        return position.x >= 0.0f && position.y >= 0.0f && position.x < static_cast<float>(m_grid.width - 1)
               && position.y < static_cast<float>(m_grid.height - 1);
    }

    float& at(int x, int z)
    {
        return m_grid.heights[static_cast<std::size_t>(z * m_grid.width + x)];
    }

    float forceAt(const Vec2& position) const
    {
        const int x = std::clamp(static_cast<int>(std::round(position.x)), 0, m_grid.width - 1);
        const int z = std::clamp(static_cast<int>(std::round(position.y)), 0, m_grid.height - 1);

        return m_grid.force[static_cast<std::size_t>(z * m_grid.width + x)];
    }

    // Высота по прямой между четырьмя отсчётами клетки и её уклон.
    float heightAndGradient(const Vec2& position, Vec2& gradient)
    {
        const int x = static_cast<int>(position.x);
        const int z = static_cast<int>(position.y);
        const float fx = position.x - static_cast<float>(x);
        const float fz = position.y - static_cast<float>(z);
        const float h00 = at(x, z);
        const float h10 = at(x + 1, z);
        const float h01 = at(x, z + 1);
        const float h11 = at(x + 1, z + 1);
        gradient = {(h10 - h00) * (1.0f - fz) + (h11 - h01) * fz, (h01 - h00) * (1.0f - fx) + (h11 - h10) * fx};

        return glm::mix(glm::mix(h00, h10, fx), glm::mix(h01, h11, fx), fz);
    }

    // Земля amount в четыре отсчёта клетки по близости к точке.
    void deposit(const Vec2& position, float amount)
    {
        const int x = std::min(static_cast<int>(position.x), m_grid.width - 2);
        const int z = std::min(static_cast<int>(position.y), m_grid.height - 2);
        const float fx = position.x - static_cast<float>(x);
        const float fz = position.y - static_cast<float>(z);
        at(x, z) += amount * (1.0f - fx) * (1.0f - fz);
        at(x + 1, z) += amount * fx * (1.0f - fz);
        at(x, z + 1) += amount * (1.0f - fx) * fz;
        at(x + 1, z + 1) += amount * fx * fz;
    }

    // Земля amount из отсчётов в радиусе подмыва, ближние - больше.
    void erode(const Vec2& position, float amount)
    {
        const int cx = static_cast<int>(position.x);
        const int cz = static_cast<int>(position.y);
        const float radius = static_cast<float>(kErosionRadius);
        float sum = 0.0f;
        const auto each = [&](auto&& visit) {
            for (int z = std::max(cz - kErosionRadius, 0); z <= std::min(cz + kErosionRadius, m_grid.height - 1); ++z) {
                for (int x = std::max(cx - kErosionRadius, 0); x <= std::min(cx + kErosionRadius, m_grid.width - 1);
                     ++x) {
                    const float distance = glm::length(Vec2(static_cast<float>(x), static_cast<float>(z)) - position);
                    if (distance < radius) {
                        visit(x, z, radius - distance);
                    }
                }
            }
        };
        // Ближайший угол клетки всегда в радиусе: sum больше нуля.
        each([&](int, int, float weight) {
            sum += weight;
        });
        each([&](int x, int z, float weight) {
            at(x, z) -= amount * weight / sum;
        });
    }

private:
    ErosionGrid& m_grid;
};

} // namespace

void erodeThermal(ErosionGrid& grid, float reposeDegrees, float seconds)
{
    if (grid.width < 2 || grid.height < 2 || seconds <= 0.0f) {
        return;
    }
    const int steps = std::max(static_cast<int>(std::round(seconds * kThermalStepsPerSecond)), 1);
    const float rise = std::tan(glm::radians(std::clamp(reposeDegrees, 0.0f, 89.0f))) * grid.step;
    std::vector<float> delta(grid.heights.size());
    std::array<float, 8> excess{};
    for (int step = 0; step < steps; ++step) {
        std::fill(delta.begin(), delta.end(), 0.0f);
        for (int z = 0; z < grid.height; ++z) {
            for (int x = 0; x < grid.width; ++x) {
                const auto index = static_cast<std::size_t>(z * grid.width + x);
                const float force = grid.force[index];
                if (force <= 0.0f) {
                    continue;
                }
                float total = 0.0f;
                float largest = 0.0f;
                for (std::size_t n = 0; n < neighbours().size(); ++n) {
                    const Neighbour& neighbour = neighbours()[n];
                    const int nx = x + neighbour.dx;
                    const int nz = z + neighbour.dz;
                    excess[n] = 0.0f;
                    if (nx < 0 || nz < 0 || nx >= grid.width || nz >= grid.height) {
                        continue;
                    }
                    const float drop = grid.heights[index]
                                       - grid.heights[static_cast<std::size_t>(nz * grid.width + nx)]
                                       - rise * neighbour.distance;
                    if (drop > 0.0f) {
                        excess[n] = drop;
                        total += drop;
                        largest = std::max(largest, drop);
                    }
                }
                if (total <= 0.0f) {
                    continue;
                }
                const float moved = kThermalShare * std::min(force, 1.0f) * largest;
                delta[index] -= moved;
                for (std::size_t n = 0; n < neighbours().size(); ++n) {
                    if (excess[n] > 0.0f) {
                        const Neighbour& neighbour = neighbours()[n];
                        delta[static_cast<std::size_t>(
                            (z + neighbour.dz) * grid.width + x + neighbour.dx
                        )] += moved * excess[n] / total;
                    }
                }
            }
        }
        for (std::size_t i = 0; i < delta.size(); ++i) {
            grid.heights[i] += delta[i];
        }
    }
}

void erodeHydraulic(ErosionGrid& grid, float seconds, std::uint32_t seed)
{
    if (grid.width < 2 || grid.height < 2 || seconds <= 0.0f) {
        return;
    }
    Random random(seed);
    // Кандидаты - равномерно по участку, каждый остаётся с вероятностью силы
    // кисти под ним: капель выходит kDropletsPerSamplePerSecond на сумму сил.
    const float expected = kDropletsPerSamplePerSecond * static_cast<float>(grid.width * grid.height) * seconds;
    const int candidates = static_cast<int>(expected + random.unit());
    DropletGrid cells(grid);
    const float right = static_cast<float>(grid.width - 1);
    const float far = static_cast<float>(grid.height - 1);
    for (int candidate = 0; candidate < candidates; ++candidate) {
        Vec2 position(random.range(0.0f, right), random.range(0.0f, far));
        if (random.unit() >= cells.forceAt(position)) {
            continue;
        }
        Vec2 direction(0.0f);
        float speed = kInitialSpeed;
        float water = kInitialWater;
        float sediment = 0.0f;
        for (int life = 0; life < kMaxLifetime; ++life) {
            Vec2 gradient;
            const float height = cells.heightAndGradient(position, gradient);
            direction = direction * kInertia - gradient * (1.0f - kInertia);
            const float length = glm::length(direction);
            if (length < kStill) {
                break;
            }
            direction /= length;
            const Vec2 next = position + direction;
            if (!cells.inside(next)) {
                break;
            }
            Vec2 unused;
            const float rise = cells.heightAndGradient(next, unused) - height;
            const float capacity = std::max(-rise, kMinSlope) * speed * water * kCapacity;
            if (sediment > capacity || rise > 0.0f) {
                // В гору - засыпать ямку позади, сколько хватит; иначе
                // оставить лишнее.
                const float amount = rise > 0.0f ? std::min(rise, sediment) : (sediment - capacity) * kDeposition;
                sediment -= amount;
                cells.deposit(position, amount);
            } else {
                // Не глубже перепада: иначе капля роет яму под собой.
                const float amount = std::min((capacity - sediment) * kErosion * cells.forceAt(position), -rise);
                cells.erode(position, amount);
                sediment += amount;
            }
            speed = std::sqrt(std::max(speed * speed - rise * kGravity, 0.0f));
            water *= 1.0f - kEvaporation;
            position = next;
        }
        cells.deposit(position, sediment);
    }
}

} // namespace yqlora::editor
