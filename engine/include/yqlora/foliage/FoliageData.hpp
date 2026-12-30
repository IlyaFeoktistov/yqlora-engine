#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Prefab.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace yqlora {

inline constexpr std::string_view kFoliageFileExtension = ".yfoliage";

// Сторона ячейки растительности в метрах по X и Z мира: коллайдеры
// экземпляров ячейки - одно неподвижное составное тело, поэтому десять
// тысяч деревьев - несколько сотен тел, а не десять тысяч.
inline constexpr float kFoliageCell = 32.0f;

// Любой вид - для выборки по виду (Foliage::removeInRadius).
inline constexpr std::uint32_t kAnyFoliageKind = ~std::uint32_t{0};

// Вид экземпляров: префаб (или модель), из которого берутся меши и
// коллайдеры, и как его рисовать.
struct FoliageKind {
    Ref<Prefab> prefab{};
    bool castShadows = true;
    // Дальше стольких метров от камеры экземпляры не рисуются; 0 - всегда.
    float maxDistance = 0.0f;
    // Сдвиг уровня детализации, как MeshRenderer::lodBias.
    int lodBias = 0;

    bool operator==(const FoliageKind&) const = default;
};

// Экземпляр: вид (номер в FoliageData::kinds) и место в осях узла Foliage.
struct FoliageInstance {
    Vec3 position{0.0f};
    Quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    float scale = 1.0f;
    std::uint32_t kind = 0;

    bool operator==(const FoliageInstance&) const = default;
};

// Расставленные экземпляры (деревья, кусты, камни): файл .yfoliage, его
// рисует и сталкивает компонент Foliage. Экземпляры лежат подряд байтами,
// а не записями сцены: их бывают десятки тысяч.
struct FoliageData {
    static constexpr std::string_view kResourceKind = kinds::kFoliage;

    std::vector<FoliageKind> kinds{};
    std::vector<FoliageInstance> instances{};

    bool operator==(const FoliageData&) const = default;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::FoliageKind,
    field("prefab", &yqlora::FoliageKind::prefab),
    field("castShadows", &yqlora::FoliageKind::castShadows),
    field("maxDistance", &yqlora::FoliageKind::maxDistance).range(0.0f, 100000.0f),
    field("lodBias", &yqlora::FoliageKind::lodBias)
)

// Поля - только виды: экземпляры ставит кисть, их в инспекторе нет.
YQLORA_RECORD(yqlora::FoliageData, field("kinds", &yqlora::FoliageData::kinds))
