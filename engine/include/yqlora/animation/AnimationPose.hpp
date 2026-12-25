#pragma once

#include "yqlora/animation/AnimationBinding.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"

#include <cstdint>
#include <map>
#include <tuple>

namespace yqlora {

// Как слой анимации ложится на то, что под ним: Override заменяет значения
// (с весом слоя - смешивает), Additive прибавляет отличие анимации от её
// первого кадра (дыхание, отдача поверх любой позы).
enum class AnimationBlend : std::uint8_t {
    Override,
    Additive,
};

// Значения свойств по целям: что даёт анимация в свой момент или смесь
// нескольких. Поза ещё не в сцене: её пишет write.
class YQLORA_API AnimationPose {
public:
    void set(const AnimationTarget& target, PropertyValue value);
    // nullptr - у позы нет значения этой цели.
    const PropertyValue* find(const AnimationTarget& target) const;

    void clear()
    {
        m_values.clear();
    }

    bool empty() const
    {
        return m_values.empty();
    }

    // Обход по целям: f(target, value).
    template <typename F>
    void forEach(F&& f) const
    {
        for (const auto& [key, entry] : m_values) {
            f(entry.first, entry.second);
        }
    }

    // Пишет значения в свойства сцены. false, если какой-то цели в ней уже нет.
    bool write(const Scene& scene) const;

private:
    using Key = std::tuple<NodeId, ComponentId, const Property*>;
    std::map<Key, std::pair<AnimationTarget, PropertyValue>> m_values;
};

// Значение свойства target в сцене сейчас; nullopt - цели нет.
YQLORA_API std::optional<PropertyValue> readTarget(const AnimationTarget& target, const Scene& scene);

// Смесь a и b по типу свойства: t = 0 - a, 1 - b. Числа и векторы -
// линейно, кватернион (PropertyHint::Quaternion) - по кратчайшей дуге с
// нормировкой, ступеньки - b с половины пути.
YQLORA_API PropertyValue blendValue(const PropertyValue& a, const PropertyValue& b, float t, const Property& property);

// base плюс отличие value от reference с весом weight: числа и векторы
// складываются, кватернион домножается на поворот от reference к value,
// взятый на долю weight; у ступенек остаётся base.
YQLORA_API PropertyValue addValue(
    const PropertyValue& base,
    const PropertyValue& value,
    const PropertyValue& reference,
    float weight,
    const Property& property
);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::AnimationBlend, "Override", "Additive")
