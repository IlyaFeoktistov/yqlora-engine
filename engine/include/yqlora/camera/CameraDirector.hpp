#pragma once

#include "yqlora/camera/CameraPose.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <optional>
#include <span>

namespace yqlora {

class Camera3D;
class CameraRig;
class CameraSystem;

// Режиссёр на узле Camera3D: каждый кадр ставит камеру в позу включённого
// рига сцены с наибольшим приоритетом (при равном - включённого позже), а
// когда риг сменился, плавно ведёт её от прежней позы к позе нового рига за
// его переход. Новый риг в это время движется, поэтому переход приходит в
// живую позу. Смена посреди перехода начинается с промежуточной позы. Риги
// на узле самого режиссёра не участвуют. Без включённого рига камера стоит,
// где была.
class YQLORA_API CameraDirector final : public Component {
public:
    YQLORA_TYPE(CameraDirector, Component)

    // Переход к ригу, у которого нет своего.
    const CameraBlend& defaultBlend() const
    {
        return m_defaultBlend;
    }

    void setDefaultBlend(const CameraBlend& blend);

    // Риг, позу которого камера держит или к которому идёт.
    ComponentRef<CameraRig> activeRig() const
    {
        return m_active;
    }

    bool isBlending() const
    {
        return m_blending;
    }

    // Заканчивает переход сразу: камера встаёт в позу рига.
    void cut()
    {
        m_blending = false;
    }

    // Риг сменился: прежний и новый (пустые ссылки - рига нет).
    Event<ComponentRef<>, ComponentRef<>> onRigChanged;

protected:
    void onEnable() override;
    void onEnterScene() override;
    void onExitScene() override;

private:
    friend class CameraSystem;

    // Кадр режиссёра среди ригов сцены rigs; deltaSeconds и unscaledDelta -
    // игровое и настоящее время кадра.
    void direct(std::span<CameraRig* const> rigs, float deltaSeconds, float unscaledDelta);
    const CameraRig* choose(std::span<CameraRig* const> rigs) const;

    CameraBlend m_defaultBlend;
    ComponentRef<CameraRig> m_active;
    bool m_blending = false;
    CameraBlend m_blend;
    float m_elapsed = 0.0f;
    // Поза камеры, с которой начался переход.
    CameraPose m_from;
    // Свой угол обзора камеры, к которому она возвращается у рига без угла,
    // и угол, который режиссёр поставил последним: другой угол у камеры -
    // его сменила игра, он и становится своим.
    float m_baseFov = 0.0f;
    std::optional<float> m_writtenFov;
};

} // namespace yqlora
