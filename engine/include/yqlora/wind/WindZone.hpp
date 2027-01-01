#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Noise.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/ZoneShape.hpp"

namespace yqlora {

inline constexpr float kDefaultWindSpeed = 3.0f;
inline constexpr float kDefaultWindTurbulence = 0.3f;
inline constexpr float kDefaultTurbulenceScale = 10.0f;
inline constexpr float kDefaultGustStrength = 0.5f;
inline constexpr float kDefaultGustFrequency = 6.0f;
inline constexpr float kDefaultGustScale = 20.0f;
// Меньше - шум мельче точности float на больших координатах мира.
inline constexpr float kMinWindNoiseScale = 0.1f;

// Зона ветра на узле: внутри своей формы дует со скоростью speed вдоль оси
// вперёд узла (-Z), снаружи гаснет по краю формы. Ветер сцены в точке -
// сумма зон (WindSystem::velocityAt); без зон ветра нет. Направление гуляет
// турбулентностью, сила растёт и спадает порывами, оба - шумом, который
// ветер несёт с собой. Значения меняются на ходу.
class YQLORA_API WindZone final : public Component {
public:
    YQLORA_TYPE(WindZone, Component)

    WindZone();

    ZoneShape shape{.type = ZoneShapeType::Global};
    // Метры в секунду. Отрицательная дует назад (у radial - тянет к центру).
    float speed = kDefaultWindSpeed;
    // Дует от центра узла наружу, а не вдоль оси: взрыв, поток от винта.
    bool radial = false;
    // 0..1: доля скорости, на которую гуляет направление.
    float turbulence = kDefaultWindTurbulence;
    // Метров на одно колебание направления.
    float turbulenceScale = kDefaultTurbulenceScale;
    // Доля скорости, которую добавляет порыв на пике.
    float gustStrength = kDefaultGustStrength;
    // Порывов в минуту, в среднем.
    float gustFrequency = kDefaultGustFrequency;
    // Ширина порыва поперёк ветра, метры.
    float gustScale = kDefaultGustScale;

    int seed() const
    {
        return m_noise.settings().seed;
    }

    void setSeed(int seed);

    // Скорость ветра этой зоны в точке point (мир) в момент time (секунды
    // игры сцены), метры в секунду; вне формы - ноль.
    Vec3 velocityAt(const Vec3& point, float time) const;

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    // Один шум на все составляющие: они берут его в разнесённых точках.
    Noise m_noise;
};

} // namespace yqlora
