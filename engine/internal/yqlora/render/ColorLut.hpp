#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Расширение файлов таблиц цветокоррекции: формат Adobe/Resolve .cube.
inline constexpr std::string_view kCubeLutFileExtension = ".cube";

// Таблица цветокоррекции (3D LUT): цвет на входе в пределах domain - цвет на
// выходе. Узлов size по каждой оси, values - по возрастанию красного,
// затем зелёного, затем синего, как в файле .cube.
struct ColorLutData {
    static constexpr std::string_view kResourceKind = kinds::kColorLut;

    int size = 0;
    Vec3 domainMin{0.0f};
    Vec3 domainMax{1.0f};
    std::vector<Vec3> values;

    bool operator==(const ColorLutData&) const = default;
};

// Цвет таблицы lut для color, между узлами - линейно по трём осям.
YQLORA_API Vec3 sampleColorLut(const ColorLutData& lut, const Vec3& color);

// Разбор текста .cube: LUT_3D_SIZE, DOMAIN_MIN, DOMAIN_MAX и строки по три
// числа; TITLE и комментарии пропускаются. nullopt и error - файл не таблица.
YQLORA_API std::optional<ColorLutData> parseCubeLut(std::string_view text, std::string& error);

class YQLORA_API ColorLutLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
