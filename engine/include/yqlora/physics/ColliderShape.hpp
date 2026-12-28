#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <variant>

namespace yqlora {

// Фигура коллайдера в его собственных осях, с центром в начале координат:
// что коллайдер описывает, без типов физической библиотеки. Форму из неё
// строит физика движка. Оси капсулы и цилиндра - по Y.
struct BoxShape {
    Vec3 halfExtents{0.5f};
};

struct SphereShape {
    float radius = 0.5f;
};

// halfHeight - половина прямой части, без полусфер.
struct CapsuleShape {
    float radius = 0.5f;
    float halfHeight = 0.5f;
};

struct CylinderShape {
    float radius = 0.5f;
    float halfHeight = 1.0f;
};

// Откуда коллайдер-меш (MeshCollider, ConvexCollider) берёт меш: своё
// свойство mesh или то, что рисует MeshRenderer его узла, включая меш из
// кода (фигура блокаута) - тогда столкновение всегда совпадает с картинкой.
enum class MeshSource : std::uint8_t {
    Mesh,
    Renderer,
};

// Треугольники меша (convex false) или их выпуклая оболочка (true).
struct MeshShape {
    ResourceId mesh = 0;
    bool convex = false;
};

// Земля ландшафта своего узла (TerrainCollider): форму строит физика по его
// высотам, дырам и слоям.
struct HeightFieldShape {};

using ColliderShape = std::variant<BoxShape, SphereShape, CapsuleShape, CylinderShape, MeshShape, HeightFieldShape>;

// Фигура под масштабом осей scale (масштаб узлов до тела): размеры
// умножаются на него. Шар берёт наибольшую ось, капсула и цилиндр -
// наибольшую из X и Z для радиуса, высота - по Y (полусферы капсулы
// остаются круглыми). uniformLost - оси, которые фигура должна была бы
// держать равными, разные: шар или круг сечения уже не тот, что на экране.
// Меш и земля ландшафта не меняются: их масштаб - у формы физики.
YQLORA_API ColliderShape scaledShape(const ColliderShape& shape, const Vec3& scale, bool& uniformLost);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::MeshSource, "Mesh", "Renderer")
