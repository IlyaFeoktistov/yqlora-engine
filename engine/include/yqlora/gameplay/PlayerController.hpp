#pragma once

#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <cstdint>
#include <string>

namespace yqlora {

class CharacterController;
class Input;
class Node3D;

// Относительно чего "вперёд": Camera - куда смотрит камера, по земле;
// World - вдоль -Z мира; Self - куда смотрит сам узел, а MoveX его
// поворачивает ("танковое" управление).
enum class MoveSpace : std::uint8_t {
    Camera,
    World,
    Self,
};

// Куда поворачивается узел: ToMovement - туда, куда идёт; ToCamera - туда,
// куда смотрит камера (стрельба от третьего лица); None - поворотом ведёт
// другой (FirstPersonCamera через yawNode, свой код).
enum class FacingMode : std::uint8_t {
    ToMovement,
    ToCamera,
    None,
};

// Действие держат (Hold) или нажатием включают и выключают (Toggle).
enum class ButtonMode : std::uint8_t {
    Hold,
    Toggle,
};

// Значения по умолчанию - человек ростом 1.8 м в обычной игре от третьего
// лица: идёт 4 м/с, бежит 7 м/с, прыгает на 1.2 м.
inline constexpr float kDefaultWalkSpeed = 4.0f;
inline constexpr float kDefaultSprintSpeed = 7.0f;
inline constexpr float kDefaultCrouchSpeed = 2.0f;
// До полной скорости за 0.1 с, остановка - тоже.
inline constexpr float kDefaultMoveAcceleration = 40.0f;
inline constexpr float kDefaultMoveDeceleration = 40.0f;
inline constexpr float kDefaultAirControl = 0.3f;
inline constexpr float kDefaultJumpHeight = 1.2f;
// Секунды, на которые прыжок прощает опоздание с края и раннее нажатие.
inline constexpr float kDefaultCoyoteTime = 0.1f;
inline constexpr float kDefaultJumpBuffer = 0.1f;
// Доля скорости подъёма, которая остаётся, когда прыжок отпустили рано.
inline constexpr float kDefaultJumpCut = 0.5f;
inline constexpr float kDefaultMaxFallSpeed = 50.0f;
inline constexpr float kDefaultCrouchHeight = 1.0f;
// Градусы в секунду: полный разворот за четверть секунды.
inline constexpr float kDefaultTurnSpeed = 720.0f;
// Удерживаемый щелчок обновляет цель не чаще, с.
inline constexpr float kClickRepeatSeconds = 0.25f;

// Ходьба игрока клавишами и стиком без своего скрипта: превращает действия
// ввода в скорость CharacterController того же узла - направление от
// камеры, бег, приседание, прыжок с запасом по времени, гравитация,
// разгон и торможение, поворот по ходу. Собран только из открытого API
// (ввод, контроллер персонажа, мир физики): игра, которой он не подходит,
// пишет своё на тех же вызовах. Устройство - docs/architecture/gameplay.md.
class YQLORA_API PlayerController final : public Component {
public:
    YQLORA_TYPE(PlayerController, Component)

    bool inputEnabled() const
    {
        return m_inputEnabled;
    }

    // Выключен - ввод не действует, игроком ведёт код: setMoveInput, jump,
    // setSprinting, setCrouching.
    void setInputEnabled(bool enabled)
    {
        m_inputEnabled = enabled;
    }

    MoveSpace moveSpace() const
    {
        return m_moveSpace;
    }

    void setMoveSpace(MoveSpace space)
    {
        m_moveSpace = space;
    }

    // Камера для MoveSpace::Camera и FacingMode::ToCamera; пусто - главная
    // камера сцены.
    const NodeRef& camera() const
    {
        return m_camera;
    }

    void setCamera(const NodeRef& camera)
    {
        m_camera = camera;
    }

    float walkSpeed() const
    {
        return m_walkSpeed;
    }

    void setWalkSpeed(float metersPerSecond);

    float sprintSpeed() const
    {
        return m_sprintSpeed;
    }

    void setSprintSpeed(float metersPerSecond);

    float crouchSpeed() const
    {
        return m_crouchSpeed;
    }

    void setCrouchSpeed(float metersPerSecond);

    float acceleration() const
    {
        return m_acceleration;
    }

    void setAcceleration(float metersPerSecondSquared);

    float deceleration() const
    {
        return m_deceleration;
    }

    void setDeceleration(float metersPerSecondSquared);

    // Доля разгона и торможения в воздухе, 0..1.
    float airControl() const
    {
        return m_airControl;
    }

    void setAirControl(float share);

    float jumpHeight() const
    {
        return m_jumpHeight;
    }

    void setJumpHeight(float meters);

    // Прыжков до приземления: 2 - двойной прыжок, 0 - прыжка нет.
    int maxJumps() const
    {
        return m_maxJumps;
    }

    void setMaxJumps(int jumps);

    float coyoteTime() const
    {
        return m_coyoteTime;
    }

    void setCoyoteTime(float seconds);

    float jumpBuffer() const
    {
        return m_jumpBuffer;
    }

    void setJumpBuffer(float seconds);

    float jumpCut() const
    {
        return m_jumpCut;
    }

    void setJumpCut(float share);

    // Гравитация мира физики умножается на это.
    float gravityScale() const
    {
        return m_gravityScale;
    }

    void setGravityScale(float scale)
    {
        m_gravityScale = scale;
    }

    float maxFallSpeed() const
    {
        return m_maxFallSpeed;
    }

    void setMaxFallSpeed(float metersPerSecond);

    ButtonMode sprintMode() const
    {
        return m_sprintMode;
    }

    void setSprintMode(ButtonMode mode)
    {
        m_sprintMode = mode;
    }

    ButtonMode crouchMode() const
    {
        return m_crouchMode;
    }

    void setCrouchMode(ButtonMode mode)
    {
        m_crouchMode = mode;
    }

    // Высота капсулы сидя, м; стоя - высота контроллера при входе в сцену.
    float crouchHeight() const
    {
        return m_crouchHeight;
    }

    void setCrouchHeight(float meters);

    FacingMode facing() const
    {
        return m_facing;
    }

    void setFacing(FacingMode facing)
    {
        m_facing = facing;
    }

    float turnSpeed() const
    {
        return m_turnSpeed;
    }

    void setTurnSpeed(float degreesPerSecond);

    // Ходьба по щелчку: действие clickAction ведёт игрока туда, куда указывает
    // курсор, - по карте навигации через NavigationAgent того же узла.
    // Клавиши движения прерывают путь по щелчку.
    bool clickToMove() const
    {
        return m_clickToMove;
    }

    void setClickToMove(bool enabled)
    {
        m_clickToMove = enabled;
    }

    const std::string& clickAction() const
    {
        return m_clickAction;
    }

    void setClickAction(std::string action)
    {
        m_clickAction = std::move(action);
    }

    // Узел-метка цели щелчка: ставится в цель и виден, пока игрок идёт.
    const NodeRef& clickMarker() const
    {
        return m_clickMarker;
    }

    void setClickMarker(const NodeRef& marker)
    {
        m_clickMarker = marker;
    }

    // Идти к точке экрана (пиксели экрана игры): луч из камеры, точка
    // попадания - ближайшая точка карты навигации. false - не во что попасть,
    // рядом нет карты или пути.
    bool moveToScreenPoint(const Vec2& point);
    // Идти к точке мира (ближайшей на карте навигации).
    bool moveTo(const Vec3& point);

    const std::string& moveXAction() const
    {
        return m_moveXAction;
    }

    void setMoveXAction(const std::string& action)
    {
        m_moveXAction = action;
    }

    const std::string& moveYAction() const
    {
        return m_moveYAction;
    }

    void setMoveYAction(const std::string& action)
    {
        m_moveYAction = action;
    }

    const std::string& jumpAction() const
    {
        return m_jumpAction;
    }

    void setJumpAction(const std::string& action)
    {
        m_jumpAction = action;
    }

    const std::string& sprintAction() const
    {
        return m_sprintAction;
    }

    void setSprintAction(const std::string& action)
    {
        m_sprintAction = action;
    }

    const std::string& crouchAction() const
    {
        return m_crouchAction;
    }

    void setCrouchAction(const std::string& action)
    {
        m_crouchAction = action;
    }

    // Движение из кода при выключенном вводе: x - вправо, y - вперёд, как
    // MoveX и MoveY; длина больше 1 приводится к 1.
    void setMoveInput(float x, float y);
    // Прыгнуть: как нажатие прыжка, с тем же запасом jumpBuffer.
    void jump();
    void setSprinting(bool sprinting);
    void setCrouching(bool crouching);

    // Скорость, которую он просит у контроллера, м/с.
    const Vec3& velocity() const
    {
        return m_velocity;
    }

    // Подменяет скорость: возрождение гасит её, отбрасывание и батут
    // задают свою. Дальше её меняют разгон, торможение и гравитация.
    void setVelocity(const Vec3& velocity)
    {
        m_velocity = velocity;
    }

    bool isSprinting() const;

    bool isCrouching() const
    {
        return m_crouching;
    }

    // В воздухе по-настоящему: прыгнул или сошёл с края и прошло время
    // coyoteTime. Кадр без земли на ступеньке - ещё не в воздухе.
    bool isAirborne() const
    {
        return m_jumpsUsed > 0;
    }

    Event<> onJumped;
    // Приземлился: скорость падения перед касанием, м/с (по ней игра
    // считает урон от падения).
    Event<float> onLanded;
    Event<bool> onCrouchChanged;

protected:
    void onEnterScene() override;
    void onUpdate(float deltaSeconds) override;

private:
    struct Wish {
        Vec2 move{0.0f};
        bool jumpPressed = false;
        bool jumpReleased = false;
        bool sprint = false;
        bool crouch = false;
    };

    Wish readWish();
    // Вперёд по земле для MoveSpace (единичный); без камеры - вперёд узла.
    Vec3 groundForward(const Node3D& node) const;
    const Node3D* cameraNode() const;
    void crouch(CharacterController& controller, bool wanted);
    void jumpAndFall(const CharacterController& controller, const Wish& wish, float deltaSeconds);
    void face(Node3D& node, float deltaSeconds, float turnInput);
    float gravity() const;
    // Щелчок или удержание clickAction ведут к точке под курсором.
    void handleClick(float deltaSeconds);
    // Метка цели: видна в цели, пока агент идёт.
    void updateMarker(bool moving);

    bool m_inputEnabled = true;
    MoveSpace m_moveSpace = MoveSpace::Camera;
    NodeRef m_camera;
    float m_walkSpeed = kDefaultWalkSpeed;
    float m_sprintSpeed = kDefaultSprintSpeed;
    float m_crouchSpeed = kDefaultCrouchSpeed;
    float m_acceleration = kDefaultMoveAcceleration;
    float m_deceleration = kDefaultMoveDeceleration;
    float m_airControl = kDefaultAirControl;
    float m_jumpHeight = kDefaultJumpHeight;
    int m_maxJumps = 1;
    float m_coyoteTime = kDefaultCoyoteTime;
    float m_jumpBuffer = kDefaultJumpBuffer;
    float m_jumpCut = kDefaultJumpCut;
    float m_gravityScale = 1.0f;
    float m_maxFallSpeed = kDefaultMaxFallSpeed;
    ButtonMode m_sprintMode = ButtonMode::Hold;
    ButtonMode m_crouchMode = ButtonMode::Hold;
    float m_crouchHeight = kDefaultCrouchHeight;
    FacingMode m_facing = FacingMode::ToMovement;
    float m_turnSpeed = kDefaultTurnSpeed;
    std::string m_moveXAction = "MoveX";
    std::string m_moveYAction = "MoveY";
    std::string m_jumpAction = "Jump";
    std::string m_sprintAction = "Sprint";
    std::string m_crouchAction = "Crouch";
    bool m_clickToMove = false;
    std::string m_clickAction = "Fire";
    NodeRef m_clickMarker;
    // Сколько секунд до следующего обновления цели при удержании.
    float m_clickRepeat = 0.0f;

    // Состояние.
    Vec3 m_velocity{0.0f};
    Vec2 m_codeMove{0.0f};
    bool m_codeJump = false;
    bool m_sprintWanted = false;
    bool m_crouchWanted = false;
    bool m_crouching = false;
    float m_standHeight = 0.0f;
    bool m_wasGrounded = false;
    // С тех пор как ушёл с земли и сколько ещё ждёт нажатие прыжка, с.
    float m_sinceGrounded = 0.0f;
    float m_bufferedJump = 0.0f;
    int m_jumpsUsed = 0;
    // Подъём идёт от прыжка: его можно обрезать отпусканием.
    bool m_rising = false;
    // Вертикальная скорость, с которой он движется в этом кадре.
    float m_fallStep = 0.0f;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::MoveSpace, "Camera", "World", "Self")
YQLORA_ENUM_NAMES(yqlora::FacingMode, "ToMovement", "ToCamera", "None")
YQLORA_ENUM_NAMES(yqlora::ButtonMode, "Hold", "Toggle")
