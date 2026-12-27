#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/ZoneShape.hpp"

namespace yqlora {

inline constexpr float kDefaultFogVolumeDensity = 0.05f;
inline constexpr float kDefaultFogNoiseScale = 2.0f;
// Метры: мельче клубы - шум мельче ячейки сетки тумана.
inline constexpr float kMinFogNoiseScale = 0.1f;

// Объём тумана на узле: внутри своей формы сгущает объёмный туман камеры
// (VolumetricFog) своей плотностью и цветом, снаружи гаснет по краю формы.
// Шум делает его клубами, ветер их несёт: дым над костром, туман в низине,
// пар над водой.
class YQLORA_API FogVolume final : public Component {
public:
    YQLORA_TYPE(FogVolume, Component)

    ZoneShape shape;
    // Ослабление света на метр, добавленное к туману камеры.
    float density = kDefaultFogVolumeDensity;
    // Доля ослабленного света, которая рассеивается (sRGB): цвет этого тумана.
    Vec3 albedo{0.9f};
    // Размер клубов шума, метры.
    float noiseScale = kDefaultFogNoiseScale;
    // Насколько клубы видны: 0 - ровный туман, 1 - от пустоты до двойной
    // плотности.
    float noiseStrength = 0.5f;
    // Скорость, с которой клубы плывут, метры в секунду (мир).
    Vec3 wind{0.0f};

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

} // namespace yqlora
