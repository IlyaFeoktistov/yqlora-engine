#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <cstdint>
#include <string>

namespace yqlora {

// Как агент проходит связь.
enum class NavigationLinkKind : std::uint8_t {
    // Прыжок по дуге высотой jumpHeight над прямой.
    Jump,
    // Подъём или спуск по прямой (лестница, канат) со скоростью speed.
    Climb,
};

// Связь по умолчанию: прыжок на два метра вперёд, полметра над прямой, за
// время пути со скоростью 3 м/с.
inline constexpr Vec3 kDefaultNavigationLinkEnd{0.0f, 0.0f, -2.0f};
inline constexpr float kDefaultNavigationLinkRadius = 0.5f;
inline constexpr float kDefaultNavigationLinkSpeed = 3.0f;
inline constexpr float kDefaultNavigationLinkJumpHeight = 0.5f;

// Связь двух мест карты, которых Recast сам не соединит: прыжок с уступа,
// лестница, канат. Начало - узел, конец - точка end в осях узла; каждый
// конец ищет карту в радиусе radius. Запекается с областью своей ветки.
class YQLORA_API NavigationLink3D : public Node3D {
public:
    explicit NavigationLink3D(std::string name = "NavigationLink3D");

    YQLORA_TYPE(NavigationLink3D, Node3D)

    Vec3 end = kDefaultNavigationLinkEnd;
    // Проходится в обе стороны; выключено - только от начала к концу.
    bool bidirectional = true;
    float radius = kDefaultNavigationLinkRadius;
    NavigationLinkKind kind = NavigationLinkKind::Jump;
    // Скорость прохода, м/с.
    float speed = kDefaultNavigationLinkSpeed;
    float jumpHeight = kDefaultNavigationLinkJumpHeight;
    // Область из раздела Navigation; пусто - Walkable.
    std::string area;

    Vec3 worldEnd() const
    {
        return toWorld(end);
    }
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::NavigationLinkKind, "Jump", "Climb")
