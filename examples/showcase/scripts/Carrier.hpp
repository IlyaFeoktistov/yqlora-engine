#pragma once

// Переноска тел: игрок с Carrier поднимает тело с Carriable клавишей
// взаимодействия, держит его перед камерой, отпускает той же клавишей и
// бросает кнопкой Fire (левая кнопка мыши).

#include <yqlora/scene/Node.hpp>
#include <yqlora/scripting/Script.hpp>

#include <cstdint>

class Carrier : public yqlora::Script {
public:
    YQLORA_SCRIPT(Carrier)

    yqlora::NodeRef camera;
    float holdDistance = 1.8f;
    float holdHeight = 1.3f;
    float throwSpeed = 12.0f;

    YQLORA_FIELDS(
        field("camera", &Carrier::camera).tooltip("Where the carried body is held: in front of this node"),
        field("holdDistance", &Carrier::holdDistance).min(0.5f).tooltip("How far in front of the player, m"),
        field("holdHeight", &Carrier::holdHeight).min(0.0f).tooltip("Height of the hold point above the player, m"),
        field("throwSpeed", &Carrier::throwSpeed).min(0.0f).tooltip("Speed of a thrown body, m/s")
    )

    // Поднять тело или, если в руках уже есть, отпустить его.
    void toggle(yqlora::NodeRef body);
    void release();
    void throwHeld();

    yqlora::NodeRef held() const
    {
        return m_held;
    }

protected:
    void onUpdate(float deltaSeconds) override;
    void onFixedUpdate(float stepSeconds) override;
    void onDisable() override;

private:
    yqlora::NodeRef m_held;
    float m_heldGravity = 1.0f;
    // Кадр последнего нажатия, которое уже обработано: E отпускает тело и
    // через Carrier, и через Interactable, а должна один раз.
    std::uint64_t m_handledFrame = 0;
};
