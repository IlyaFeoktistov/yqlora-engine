#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/math/Noise.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/terrain/TerrainConstants.hpp"
#include "yqlora/terrain/TerrainRegion.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {
struct TerrainData;
} // namespace yqlora

namespace yqlora::editor {

// Инструмент панели "Ландшафт".
enum class TerrainTool : std::uint8_t {
    Raise,
    Lower,
    Smooth,
    Flatten,
    SetHeight,
    Terrace,
    ThermalErosion,
    HydraulicErosion,
    // Поднимает и опускает землю по шуму в осях мира.
    Noise,
    Paint,
    CutHoles,
    FillHoles,
    PaintDetails,
    EraseDetails,
};

// Штамп кисти: маска 0..1, width x height, строки вдоль +X (тексель (0, 0)
// - у угла с наименьшими x и z).
struct TerrainStamp {
    int width = 0;
    int height = 0;
    std::vector<float> mask{};
};

// Правила краски: слой ложится только там, где они пускают; у границы
// правила вес гаснет плавно (kRuleSlopeFade, kRuleHeightFade).
struct TerrainPaintRule {
    bool bySlope = false;
    float minSlope = 0.0f; // градусы
    float maxSlope = 30.0f;
    bool byHeight = false;
    float minHeight = 0.0f; // метры
    float maxHeight = 100.0f;
    // Слой, поверх которого не красить (дорога под травой);
    // kNoTerrainLayer - любой.
    int avoidLayer = kNoTerrainLayer;
};

// Кисть: круг radius метров в осях ландшафта, сила 0..1, falloff - доля
// радиуса у края, где сила плавно гаснет до нуля. height - высота для
// SetHeight, layer - слой для Paint, detail - вид мелочи для PaintDetails и
// EraseDetails. Террасы: ступени terraceStep метров,
// terraceFlat - доля ступени, что остаётся ровной. reposeAngle - самый
// крутой склон, что держится у термической эрозии. Со штампом сила - его
// маска на квадрате со стороной 2 * radius, повёрнутом на stampRotation
// градусов, а falloff не действует.
struct TerrainBrush {
    float radius = 8.0f;
    float strength = 0.5f;
    float falloff = 0.5f;
    float height = 0.0f;
    int layer = 0;
    int detail = 0;
    float terraceStep = 2.0f;
    float terraceFlat = 0.7f;
    float reposeAngle = 35.0f;
    std::shared_ptr<const TerrainStamp> stamp{};
    float stampRotation = 0.0f;
    TerrainPaintRule rule{};
    // Шум кисти Noise; nullptr - кисть ничего не меняет. Он берётся в осях
    // мира (toWorld - из осей ландшафта в мир), поэтому штрихи по соседним
    // местам и соседним ландшафтам сходятся без швов.
    std::shared_ptr<const Noise> noise{};
    Mat4 toWorld{1.0f};
};

inline constexpr float kMinTerrainBrushRadius = 0.25f;
inline constexpr float kMaxTerrainBrushRadius = 256.0f;
// Скорость кистей при силе 1 в середине: подъём в метрах за секунду, доля
// пути к цели за секунду у сглаживания и выравнивания (больше 1 - к цели
// почти сразу), вес слоя за секунду у краски.
inline constexpr float kTerrainRaiseRate = 4.0f;
inline constexpr float kTerrainBlendRate = 6.0f;
inline constexpr float kTerrainPaintRate = 3.0f;
// Ширина плавной границы правил краски: градусы склона и метры высоты.
inline constexpr float kRuleSlopeFade = 3.0f;
inline constexpr float kRuleHeightFade = 1.0f;

// Сила кисти без штампа на расстоянии distance от середины, 0..1 (без
// strength).
float terrainBrushWeight(const TerrainBrush& brush, float distance);
// Сила кисти в точке offset от середины (метры), 0..1 (без strength): по
// штампу, если он есть, иначе по кругу.
float terrainBrushWeight(const TerrainBrush& brush, const Vec2& offset);

// Маска штампа из пикселей RGBA8 (width x height, строки сверху вниз, как
// у картинки): красный канал, верх картинки - к +Z ландшафта. nullptr -
// пикселей не хватает.
std::shared_ptr<const TerrainStamp> makeTerrainStamp(int width, int height, const std::vector<std::uint8_t>& rgba);

// Высоты ландшафта в метрах без шага 16 бит: их держит штрих, пока идёт,
// иначе малые правки за кадр (сглаживание, эрозия) терялись бы при
// округлении. side отсчётов на сторону через step метров.
struct TerrainHeightField {
    int side = 0;
    float step = 1.0f;
    float minHeight = 0.0f;
    float maxHeight = 0.0f;
    std::vector<float> heights{};

    // Отсчёт (x, z), за краем - ближайший на краю.
    float at(int x, int z) const;
};

TerrainHeightField terrainHeightField(const TerrainData& data);

// Новые высоты отсчётов под кистью с серединой center (оси ландшафта, x и
// z метров) за seconds секунд: Raise, Lower, Smooth, Flatten (к target),
// SetHeight (к brush.height), Terrace, ThermalErosion, HydraulicErosion
// (картина капель - по seed), Noise (подъём на значение шума, как Raise). Высоты в диапазоне ландшафта. nullopt -
// кисть вне ландшафта или инструмент не про высоты.
struct TerrainHeightEdit {
    TerrainRegion region;
    std::vector<float> heights{};
};

std::optional<TerrainHeightEdit> sculptTerrain(
    const TerrainHeightField& field,
    TerrainTool tool,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds,
    float target = 0.0f,
    std::uint32_t seed = 0
);

// Правка - в сетку высот.
void applyTerrainHeightEdit(TerrainHeightField& field, const TerrainHeightEdit& edit);

// Высота ступени террас для высоты height: ровная доля flat ступени step,
// затем плавный подъём к следующей.
float terraceHeight(float height, float step, float flat);

// Новые веса слоя brush.layer в текселях под кистью за seconds секунд, по
// правилам brush.rule.
struct TerrainWeightEdit {
    TerrainRegion region;
    std::vector<float> weights;
};

std::optional<TerrainWeightEdit> paintTerrain(
    const TerrainData& data,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds
);

// Новая плотность вида мелочи brush.detail в текселях его карты под кистью
// за seconds секунд: растёт по правилам brush.rule, а с erase - убывает
// без правил.
struct TerrainDensityEdit {
    TerrainRegion region;
    std::vector<float> densities;
};

std::optional<TerrainDensityEdit> paintTerrainDetails(
    const TerrainData& data,
    const TerrainBrush& brush,
    const Vec2& center,
    float seconds,
    bool erase
);

// Дыры отсчётов под кистью: cut - вырезать там, где сила кисти больше
// половины, иначе засыпать; остальные отсчёты области как были.
struct TerrainHoleEdit {
    TerrainRegion region;
    std::vector<std::uint8_t> holes;
};

std::optional<TerrainHoleEdit> holeTerrain(
    const TerrainData& data,
    const TerrainBrush& brush,
    const Vec2& center,
    bool cut
);

// Дыры по мешам: triangles - треугольники в осях ландшафта, по три вершины
// подряд. cut - вырезать отсчёты, где меш проходит сквозь землю (над ней
// и под ней есть его поверхность: замкнутая фигура, воткнутая в землю,
// или труба входа в пещеру), иначе засыпать все отсчёты под мешами; оба -
// с запасом margin метров вокруг. Остальные отсчёты области как были.
// nullopt - меши не над ландшафтом.
std::optional<TerrainHoleEdit> meshHoleTerrain(
    const TerrainData& data,
    std::span<const Vec3> triangles,
    float margin,
    bool cut
);

} // namespace yqlora::editor

YQLORA_ENUM_NAMES(
    yqlora::editor::TerrainTool,
    "Raise",
    "Lower",
    "Smooth",
    "Flatten",
    "SetHeight",
    "Terrace",
    "ThermalErosion",
    "HydraulicErosion",
    "Noise",
    "Paint",
    "CutHoles",
    "FillHoles",
    "PaintDetails",
    "EraseDetails"
)
