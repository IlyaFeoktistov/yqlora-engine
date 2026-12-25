#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Component.hpp"

namespace yqlora {

inline constexpr float kDefaultProbeVolume = 20.0f;
inline constexpr float kDefaultProbeSpacing = 2.0f;
inline constexpr float kMinProbeSpacing = 0.5f;
// Уши стоящего человека.
inline constexpr float kDefaultProbeHeight = 1.6f;

// Отзвук, запечённый в редакторе, вместо расчёта на ходу: в коробке size
// (оси узла, центр - узел) пробы встают на пол сеткой spacing на высоте
// height, в каждой отзвук считается при запекании. Пока слушатель в
// коробке, отклик берётся из ближних проб, а не лучами каждые четверть
// секунды; снаружи - снова на ходу. Запечённое лежит в файле data; после
// правок геометрии пробы запекают заново.
class YQLORA_API AcousticProbes final : public Component {
public:
    YQLORA_TYPE(AcousticProbes, Component)

    Vec3 size{kDefaultProbeVolume};
    float spacing = kDefaultProbeSpacing;
    float height = kDefaultProbeHeight;
    Ref<AcousticProbesAsset> data;

    // Коробка сетки проб в мире: единичный куб с центром в нуле
    // (-0.5..0.5), перенесённый в неё (для запекания); по полу она уже
    // коробки на шаг, чтобы пробы стояли посреди клеток. Единичная матрица -
    // узел не в 3D.
    Mat4 volume() const;

    // Точка point (мир) в коробке.
    bool contains(const Vec3& point) const;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

} // namespace yqlora
