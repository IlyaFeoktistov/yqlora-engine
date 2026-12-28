#pragma once

#include "yqlora/reflection/Record.hpp"

namespace yqlora {

// Прямоугольник карты ландшафта: первый отсчёт или тексель (x вдоль +X, z
// вдоль +Z осей ландшафта) и сколько их по каждой оси. У высот и дыр - в
// отсчётах сетки высот, у весов - в текселях карты весов.
struct TerrainRegion {
    int x = 0;
    int z = 0;
    int width = 0;
    int height = 0;

    bool operator==(const TerrainRegion&) const = default;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::TerrainRegion,
    field("x", &yqlora::TerrainRegion::x),
    field("z", &yqlora::TerrainRegion::z),
    field("width", &yqlora::TerrainRegion::width),
    field("height", &yqlora::TerrainRegion::height)
)
