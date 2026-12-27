#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Component.hpp"

namespace yqlora {

inline constexpr float kDefaultGiSpacing = 2.0f;
inline constexpr float kMinGiSpacing = 0.25f;
inline constexpr int kDefaultGiProbesPerFrame = 8;
inline constexpr int kMaxGiProbesPerFrame = 64;
inline constexpr float kMaxGiIntensity = 4.0f;
inline constexpr float kDefaultScreenGiRadius = 2.0f;
inline constexpr float kMaxScreenGiRadius = 20.0f;

// Живое глобальное освещение на узле: внутри коробки size (оси мира, с
// серединой в узле; поворот узла не учитывается) сетка проб через spacing
// метров ловит свет, отражённый сценой, - красная стена на солнце
// подкрашивает пол, комната с окном светла в глубине. Пробы обновляются
// по нескольку за кадр, поэтому свет следует за временем суток и
// переставленными предметами. Вне коробки - свет неба.
class YQLORA_API GiVolume final : public Component {
public:
    YQLORA_TYPE(GiVolume, Component)

    // Размер коробки по осям мира, метры.
    Vec3 size{16.0f, 8.0f, 16.0f};
    // Расстояние между пробами, метры: меньше - точнее и дороже.
    float spacing = kDefaultGiSpacing;
    // Множитель отражённого света.
    float intensity = 1.0f;
    // Проб, обновляемых за кадр: ближние к камере и давно не обновлённые -
    // первыми.
    int probesPerFrame = kDefaultGiProbesPerFrame;
    // Свет отражается многократно (через прошлые пробы), а не один раз.
    bool multipleBounces = true;
    // Экранная часть поверх проб: свет того, что видно в кадре рядом, для
    // мелочей, которых сетка не различает. Множитель (0 - выключена) и
    // дальность её лучей в метрах.
    float screenIntensity = 1.0f;
    float screenRadius = kDefaultScreenGiRadius;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

} // namespace yqlora
