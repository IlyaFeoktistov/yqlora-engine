#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Component.hpp"

#include <string>

namespace yqlora {

// Область карты навигации для коллайдеров своего узла и ветки под ним
// (дорога, болото): имя из раздела Navigation настроек проекта. Без него
// поверхность - Walkable. Учитывается при запекании.
class YQLORA_API NavigationSurface final : public Component {
public:
    YQLORA_TYPE(NavigationSurface, Component)

    std::string area;
};

} // namespace yqlora
