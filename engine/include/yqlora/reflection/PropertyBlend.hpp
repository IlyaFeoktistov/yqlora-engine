#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"

namespace yqlora {

// Значение между from (weight 0) и to (weight 1) - одно правило для полей
// любых записей, без смешивания под каждый тип. Числа, векторы и цвета идут
// линейно, целые - линейно с округлением, запись - по полям. Остальное
// (переключатели, перечисления, строки, ссылки, списки) сменяется на
// половине веса. Значения разных типов сменяются так же.
YQLORA_API PropertyValue blendProperty(const PropertyValue& from, const PropertyValue& to, float weight);

} // namespace yqlora
