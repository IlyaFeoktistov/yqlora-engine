#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/render/ImpostorBaker.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Поля материала импостера (шейдер Impostor): кадры, полусфера (0 или 1),
// центр и радиус сферы, множитель свечения.
inline constexpr std::string_view kImpostorFramesField = "frames";
inline constexpr std::string_view kImpostorHemisphereField = "hemisphere";
inline constexpr std::string_view kImpostorCenterField = "center";
inline constexpr std::string_view kImpostorRadiusField = "radius";
// Текстуры материала импостера.
inline constexpr std::string_view kImpostorColorMap = "colorMap";
inline constexpr std::string_view kImpostorNormalDepthMap = "normalDepthMap";
inline constexpr std::string_view kImpostorSurfaceMap = "surfaceMap";
inline constexpr std::string_view kImpostorEmissionMap = "emissionMap";

// Цвет кадров протягивается в непокрытые пиксели на столько пикселей от
// силуэта: мипы и смешивание кадров не тянут на край фон.
inline constexpr int kImpostorDilation = 8;

// Запечённый импостер меша модели с ключом meshKey ("mesh:Trunk").
struct ImpostorFileEntry {
    std::string meshKey;
    ImpostorBake bake;
};

// Байты файла импостеров модели (.yimpostor) из запечённого
// (ImpostorBaker): на каждый меш атласы с протянутыми краями, мипами и
// сжатием, материал импостера над ними и ImpostorData, а главный ресурс
// файла - ImpostorSetData со ссылками на них; всё в двоичной форме
// ресурсов (ImpostorLoader); source - ключ содержимого (ImpostorSetData).
// nullopt - атласы не той формы.
YQLORA_IMPORT_API std::optional<std::vector<std::uint8_t>> impostorFileBytes(
    std::vector<ImpostorFileEntry> entries,
    std::uint64_t source = 0
);

// Протягивает пиксели, покрытые по coverage (альфа атласа цвета, RGBA8),
// в непокрытые на steps пикселей внутри каждого кадра frameSize; альфа
// самого атласа цвета не меняется. bytesPerPixel - у атласа atlas.
YQLORA_IMPORT_API void dilateImpostorAtlas(
    std::vector<std::uint8_t>& atlas,
    const std::vector<std::uint8_t>& coverage,
    int side,
    int frameSize,
    int bytesPerPixel,
    int steps,
    bool keepAlpha
);

} // namespace yqlora
