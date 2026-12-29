#pragma once

#include "yqlora/physics/Collider.hpp"

namespace yqlora {

class ResourceCache;
struct TerrainLayerData;

// Земля ландшафта своего узла для столкновений: те же высоты, что видно,
// дыры без столкновений, у каждой клетки - физический материал слоя с
// наибольшим весом (песок, лёд, асфальт); у слоя без своего - material
// коллайдера. Правки ландшафта из кода доходят до столкновений до
// следующего шага. Как MeshCollider - только у неподвижных и кинематических
// тел (у динамического тела формы нет, лог говорит об этом один раз).
class YQLORA_API TerrainCollider final : public Collider {
public:
    YQLORA_TYPE(TerrainCollider, Collider)

    ColliderShape shape() const override;
    std::string_view shapeProblem() const override;
};

// Слой ландшафта под точкой мира point, если collider - TerrainCollider;
// иначе kNoTerrainLayer.
YQLORA_API int terrainLayerAt(const Collider* collider, const Vec3& point);

// Свой физический материал поверхности collider под точкой мира: у
// ландшафта - материал слоя под ней, как у столкновений клетки; у слоя без
// своего и у остальных коллайдеров - material коллайдера.
YQLORA_API Ref<PhysicsMaterialData> surfaceMaterialAt(const Collider& collider, const Vec3& point);
// Материал клеток слоя layer у collider: свой материал слоя, а у слоя без
// своего - material коллайдера.
YQLORA_API Ref<PhysicsMaterialData> terrainLayerMaterial(
    ResourceCache& resources,
    const Ref<TerrainLayerData>& layer,
    const Collider& collider
);

} // namespace yqlora
