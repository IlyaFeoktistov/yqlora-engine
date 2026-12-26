#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Component.hpp"

namespace yqlora {

inline constexpr Vec3 kDefaultNavigationObstacleSize{1.0f, 1.0f, 1.0f};

// Подвижное препятствие (ящик, дверь, телега): ящик size вокруг узла,
// повёрнутый с узлом вокруг вертикали, вырезает дыру в картах навигации во
// время игры - без перезапекания, перестраиваются только тайлы под ним.
// Сдвинулся - дыра переезжает. Дыра шире ящика на радиус агента карты.
class YQLORA_API NavigationObstacle final : public Component {
public:
    YQLORA_TYPE(NavigationObstacle, Component)

    Vec3 size = kDefaultNavigationObstacleSize;

protected:
    void onEnable() override;
    void onDisable() override;
};

} // namespace yqlora
