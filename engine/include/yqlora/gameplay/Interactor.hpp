#pragma once

#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/scene/Layers.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace yqlora {

class Interactable;
class Node3D;

enum class InteractMode : std::uint8_t {
    // Луч из камеры в центр экрана: первое лицо.
    Look,
    // Ближайший предмет в конусе перед узлом: третье лицо.
    Nearby,
};

inline constexpr float kDefaultInteractDistance = 2.5f;
inline constexpr float kDefaultInteractCone = 60.0f;

// Взаимодействие игрока с предметами (Interactable): каждый кадр выбирает
// один предмет и по действию ввода взаимодействует с ним, сразу или после
// удержания (holdTime предмета).
class YQLORA_API Interactor final : public Component {
public:
    YQLORA_TYPE(Interactor, Component)

    // Выключено - предмет выбирается, но взаимодействует только код (interact).
    bool inputEnabled() const
    {
        return m_inputEnabled;
    }

    void setInputEnabled(bool enabled)
    {
        m_inputEnabled = enabled;
    }

    InteractMode mode() const
    {
        return m_mode;
    }

    void setMode(InteractMode mode)
    {
        m_mode = mode;
    }

    // Как далеко предмет, м: длина луча или радиус поиска.
    float distance() const
    {
        return m_distance;
    }

    void setDistance(float meters);

    // Половина угла конуса Nearby вокруг взгляда узла, градусы.
    float coneAngle() const
    {
        return m_coneAngle;
    }

    void setConeAngle(float degrees);

    // Камера луча Look; пусто - главная камера сцены.
    const NodeRef& camera() const
    {
        return m_camera;
    }

    void setCamera(const NodeRef& camera)
    {
        m_camera = camera;
    }

    // Слои коллайдеров, среди которых ищется предмет и которые заслоняют его.
    LayerMask layers() const
    {
        return m_layers;
    }

    void setLayers(LayerMask layers)
    {
        m_layers = layers;
    }

    const std::string& interactAction() const
    {
        return m_interactAction;
    }

    void setInteractAction(const std::string& action)
    {
        m_interactAction = action;
    }

    // Узел выбранного предмета; пусто - ничего не выбрано.
    const NodeRef& current() const
    {
        return m_current;
    }

    // Взаимодействовать с выбранным сейчас, мимо удержания.
    void interact();

    // Откуда и куда идёт луч Look (камера и её взгляд); nullopt без камеры.
    // Для гизмо и своего прицела.
    struct Ray {
        Vec3 origin{0.0f};
        Vec3 direction{0.0f};
    };

    std::optional<Ray> lookRay() const;

    // Выбранный предмет сменился; пусто - больше ничего не выбрано.
    Event<NodeRef> onFocusChanged;

protected:
    void onUpdate(float deltaSeconds) override;
    void onDisable() override;

private:
    Interactable* pick() const;
    Interactable* pickLook() const;
    Interactable* pickNearby() const;
    Interactable* currentItem() const;
    void focus(Interactable* item);
    void readInput(Interactable& item, float deltaSeconds);

    bool m_inputEnabled = true;
    InteractMode m_mode = InteractMode::Nearby;
    float m_distance = kDefaultInteractDistance;
    float m_coneAngle = kDefaultInteractCone;
    NodeRef m_camera;
    LayerMask m_layers = kAllLayers;
    std::string m_interactAction = "Interact";
    NodeRef m_current;
    float m_held = 0.0f;
    // Удержание сработало: до отпускания снова не срабатывает.
    bool m_holdDone = false;
};

// Interactable на узле node или выше по дереву, включённый; nullptr - нет.
YQLORA_API Interactable* interactableOf(Node& node);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::InteractMode, "Look", "Nearby")
