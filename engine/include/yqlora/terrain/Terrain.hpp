#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Component.hpp"

namespace yqlora {

// Дальность самого мелкого уровня по умолчанию, метры: дальше каждый
// уровень вдвое грубее и вдвое дальше.
inline constexpr float kDefaultTerrainLodDistance = 32.0f;
inline constexpr float kMinTerrainLodDistance = 1.0f;

// Ландшафт: рисует ресурс .yterrain (высоты, слои, дыры) в осях узла -
// угол ландшафта в узле, сторона вдоль +X и +Z. Вблизи камеры сетка мелкая,
// вдали грубее (уровни детализации без щелей и скачков), материал с
// шейдером ландшафта (terrain.glsl) смешивает слои по их весам.
class YQLORA_API Terrain final : public Component {
public:
    YQLORA_TYPE(Terrain, Component)

    Ref<TerrainAsset> data{};
    // Пусто - встроенный материал ландшафта.
    Ref<MaterialAsset> material{};
    float lodDistance = kDefaultTerrainLodDistance;
    bool castShadows = true;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

} // namespace yqlora
