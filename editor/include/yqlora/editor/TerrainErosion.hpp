#pragma once

#include <cstdint>
#include <vector>

namespace yqlora::editor {

// Участок сетки высот для эрозии: width x height отсчётов через step
// метров, строки вдоль +X. force - сила кисти в каждом отсчёте, 0..1:
// где она 0, земля не срывается, но принимать осыпь и наносы может.
// Земля только переносится внутри участка, её сумма не меняется.
struct ErosionGrid {
    int width = 0;
    int height = 0;
    float step = 1.0f;
    std::vector<float> heights{};
    std::vector<float> force{};
};

// Термическая эрозия за seconds секунд: склон круче reposeDegrees
// осыпается вниз, пока не станет не круче его. Шагов -
// kThermalStepsPerSecond в секунду, за шаг отсчёт отдаёт соседям ниже
// долю лишнего перепада по силе кисти, так что ход не зависит от частоты
// кадров.
void erodeThermal(ErosionGrid& grid, float reposeDegrees, float seconds);

// Водная эрозия за seconds секунд: капли падают в отсчёты по силе кисти
// (kDropletsPerSamplePerSecond на отсчёт при силе 1), стекают по склону,
// подмывают землю там, где несут меньше, чем могут, и оставляют её там,
// где замедлились (Beyer, "Implementation of a method for hydraulic
// erosion", 2015). Капля, ушедшая за край участка или отжившая, оставляет
// остаток груза там, где была. seed - одна и та же картина при одном зерне.
void erodeHydraulic(ErosionGrid& grid, float seconds, std::uint32_t seed);

inline constexpr float kThermalStepsPerSecond = 120.0f;
inline constexpr float kDropletsPerSamplePerSecond = 0.2f;

} // namespace yqlora::editor
