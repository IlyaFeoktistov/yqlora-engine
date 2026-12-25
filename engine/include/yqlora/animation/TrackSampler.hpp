#pragma once

#include "yqlora/animation/Animation.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Curve.hpp"
#include "yqlora/reflection/Property.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Узел по пути из ключа дорожки ссылок на узлы; ссылка в никуда, если узла нет.
using NodePathResolver = std::function<NodeRef(std::string_view path)>;

// Дорожка, привязанная к свойству: значения ключей уже в виде свойства
// (перечисление - EnumValue, путь - NodeRef), а числа - кривыми Curve по
// компонентам, поэтому значение между ключами считает тот же код, что у
// кривых. Цвета (PropertyHint::Color) идут в линейном RGB: на полпути от
// красного к зелёному жёлтый, а не тёмный. Наклоны Free у цвета - в линейных
// единицах.
class YQLORA_API TrackSampler {
public:
    // nullopt и текст в error, если тип дорожки не тот, что у property, ключ
    // не того типа или такого значения перечисления нет. resolveNode нужен
    // только дорожкам ссылок на узлы.
    static std::optional<TrackSampler> make(
        const AnimationTrack& track,
        const Property& property,
        const NodePathResolver& resolveNode,
        std::string& error
    );

    // Значение в момент time; до первого ключа - первое, после последнего -
    // последнее. Дорожка без ключей - пустое значение типа.
    PropertyValue sample(float time) const;

private:
    PropertyType m_type = PropertyType::Float;
    bool m_color = false;
    // PropertyHint::Quaternion: знаки ключей выровнены, значение нормируется.
    bool m_quaternion = false;
    // Числа: кривая на компоненту.
    std::vector<Curve> m_components;
    // Ступеньки: время и значение каждого ключа.
    std::vector<float> m_times;
    std::vector<PropertyValue> m_steps;
};

} // namespace yqlora
