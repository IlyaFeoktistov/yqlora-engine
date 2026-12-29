#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/terrain/TerrainData.hpp"

#include <compare>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

class TerrainEditLog;
class WorkerPool;

// Сторона ячейки мелочи, метры: мелочь вокруг камеры заводится и
// отпускается ячейками.
inline constexpr float kDetailCell = 8.0f;

// Ячейка мелочи: вид и место в ячейках от угла ландшафта (оси ландшафта).
struct DetailCellKey {
    int kind = 0;
    int x = 0;
    int z = 0;

    auto operator<=>(const DetailCellKey&) const = default;
};

// Всё, что нужно ячейке, вырезано из данных ландшафта на главном потоке:
// рабочий поток не трогает ландшафт, который в это время правят. ground -
// кусок сетки высот и дыр вокруг ячейки, его отсчёт (0, 0) - в точке
// origin осей ландшафта; density - тексели карты плотности вида под
// ячейкой (densityWidth по X, densityHeight по Z, угол первого -
// densityOrigin, шаг densityStep).
struct DetailCellInput {
    DetailCellKey key;
    TerrainDetail kind;
    float terrainSize = 0.0f;
    TerrainData ground;
    Vec2 origin{0.0f};
    std::vector<std::uint8_t> density;
    int densityWidth = 0;
    int densityHeight = 0;
    Vec2 densityOrigin{0.0f};
    float densityStep = 1.0f;
};

// Вход ячейки key; nullopt - такого вида нет или ячейка вне ландшафта.
YQLORA_API std::optional<DetailCellInput> detailCellInput(const TerrainData& data, const DetailCellKey& key);

// Экземпляры ячейки в осях ландшафта: места, размеры, повороты и оттенки -
// из хеша ячейки, поэтому та же ячейка каждый раз даёт ту же мелочь.
// Кандидатов - плотность вида на площадь ячейки; кандидат остаётся с
// вероятностью плотности карты под ним, в дыре не остаётся.
YQLORA_API std::vector<MeshInstance> fillDetailCell(const DetailCellInput& input);

// Ячейки мелочи одного ландшафта вокруг камеры: недостающие строятся в
// рабочем потоке, дальние отпускаются, правки карт пересобирают задетые.
// Готовую ячейку видно, пока не придёт новая: правка кистью не мигает.
class YQLORA_API TerrainDetailCells {
public:
    struct Cell {
        std::vector<MeshInstance> instances;
        // По ним видеокарта узнаёт, что её копия экземпляров устарела.
        std::uint64_t id = 0;
        std::uint64_t revision = 0;
        // Границы экземпляров в осях ландшафта.
        Bounds bounds{};
    };

    TerrainDetailCells();
    ~TerrainDetailCells();

    TerrainDetailCells(const TerrainDetailCells&) = delete;
    TerrainDetailCells& operator=(const TerrainDetailCells&) = delete;

    // camera - в осях ландшафта. dataRevision другая - всё заново; edits
    // (может не быть) - пересобрать ячейки под правками высот, дыр и
    // плотности. Готовое из рабочего потока забирается здесь же.
    void update(
        const TerrainData& data,
        std::uint64_t dataRevision,
        const TerrainEditLog* edits,
        const Vec3& camera,
        WorkerPool& workers
    );

    // Дождаться всех поставленных ячеек и забрать их (тесты, снимки).
    void finish();

    const std::map<DetailCellKey, Cell>& cells() const
    {
        return m_cells;
    }

    // Сколько ячеек ещё строится.
    std::size_t pending() const;

private:
    struct Shared;

    void request(const TerrainData& data, const DetailCellKey& key, WorkerPool& workers);
    void collect();

    std::shared_ptr<Shared> m_shared;
    std::map<DetailCellKey, Cell> m_cells;
    // Заказанные ячейки: номер заказа; ответ другого номера устарел.
    std::map<DetailCellKey, std::uint64_t> m_requested;
    std::uint64_t m_nextRequest = 0;
    std::uint64_t m_dataRevision = 0;
    std::uint64_t m_editRevision = 0;
    std::uint64_t m_idBase = 0;
};

} // namespace yqlora
