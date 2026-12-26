#include "yqlora/gameplay/PlayerController.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/navigation/NavigationAgent.hpp"
#include "yqlora/navigation/NavigationWorld.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/UiInputSystem.hpp"
#include "yqlora/ui/UiSystem.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace yqlora {

void PlayerController::setWalkSpeed(float metersPerSecond)
{
    m_walkSpeed = std::max(metersPerSecond, 0.0f);
}

void PlayerController::setSprintSpeed(float metersPerSecond)
{
    m_sprintSpeed = std::max(metersPerSecond, 0.0f);
}

void PlayerController::setCrouchSpeed(float metersPerSecond)
{
    m_crouchSpeed = std::max(metersPerSecond, 0.0f);
}

void PlayerController::setAcceleration(float metersPerSecondSquared)
{
    m_acceleration = std::max(metersPerSecondSquared, 0.0f);
}

void PlayerController::setDeceleration(float metersPerSecondSquared)
{
    m_deceleration = std::max(metersPerSecondSquared, 0.0f);
}

void PlayerController::setAirControl(float share)
{
    m_airControl = std::clamp(share, 0.0f, 1.0f);
}

void PlayerController::setJumpHeight(float meters)
{
    m_jumpHeight = std::max(meters, 0.0f);
}

void PlayerController::setMaxJumps(int jumps)
{
    m_maxJumps = std::max(jumps, 0);
}

void PlayerController::setCoyoteTime(float seconds)
{
    m_coyoteTime = std::max(seconds, 0.0f);
}

void PlayerController::setJumpBuffer(float seconds)
{
    m_jumpBuffer = std::max(seconds, 0.0f);
}

void PlayerController::setJumpCut(float share)
{
    m_jumpCut = std::clamp(share, 0.0f, 1.0f);
}

void PlayerController::setMaxFallSpeed(float metersPerSecond)
{
    m_maxFallSpeed = std::max(metersPerSecond, 0.0f);
}

void PlayerController::setCrouchHeight(float meters)
{
    m_crouchHeight = std::max(meters, 0.0f);
}

void PlayerController::setTurnSpeed(float degreesPerSecond)
{
    m_turnSpeed = std::max(degreesPerSecond, 0.0f);
}

void PlayerController::setMoveInput(float x, float y)
{
    m_codeMove = {x, y};
    if (const float length = glm::length(m_codeMove); length > 1.0f) {
        m_codeMove /= length;
    }
}

void PlayerController::jump()
{
    m_codeJump = true;
}

void PlayerController::setSprinting(bool sprinting)
{
    m_sprintWanted = sprinting;
}

void PlayerController::setCrouching(bool crouching)
{
    m_crouchWanted = crouching;
}

bool PlayerController::isSprinting() const
{
    return m_sprintWanted && !m_crouching;
}

PlayerController::Wish PlayerController::readWish()
{
    Wish wish;
    wish.jumpPressed = std::exchange(m_codeJump, false);
    const Scene* scene = owner()->scene();
    const Input* input = m_inputEnabled && scene ? &scene->services().input() : nullptr;
    if (!input) {
        wish.move = m_codeMove;
        wish.sprint = m_sprintWanted;
        wish.crouch = m_crouchWanted;

        return wish;
    }
    wish.move = {input->actionValue(m_moveXAction), input->actionValue(m_moveYAction)};
    if (const float length = glm::length(wish.move); length > 1.0f) {
        wish.move /= length;
    }
    wish.jumpPressed = wish.jumpPressed || input->wasActionPressed(m_jumpAction);
    wish.jumpReleased = input->wasActionReleased(m_jumpAction);
    const auto held = [&](ButtonMode mode, const std::string& action, bool& state) {
        if (mode == ButtonMode::Hold) {
            state = input->isActionDown(action);
        } else if (input->wasActionPressed(action)) {
            state = !state;
        }

        return state;
    };
    wish.sprint = held(m_sprintMode, m_sprintAction, m_sprintWanted);
    wish.crouch = held(m_crouchMode, m_crouchAction, m_crouchWanted);

    return wish;
}

const Node3D* PlayerController::cameraNode() const
{
    const Scene* scene = owner()->scene();
    if (!scene) {
        return nullptr;
    }
    if (m_camera.id != 0) {
        return scene->find<Node3D>(m_camera);
    }
    const RenderSystem* render = scene->system<RenderSystem>();

    return render ? render->mainCamera() : nullptr;
}

Vec3 PlayerController::groundForward(const Node3D& node) const
{
    Vec3 forward = node.worldForward();
    if (m_moveSpace == MoveSpace::World) {
        forward = math::kWorldForward;
    } else if (m_moveSpace == MoveSpace::Camera) {
        if (const Node3D* camera = cameraNode()) {
            // Камера, смотрящая отвесно вниз: вперёд - куда у неё верх.
            forward = std::abs(camera->worldForward().y) < 1.0f - math::kEpsilon ? camera->worldForward()
                                                                                 : camera->worldUp();
        }
    }
    forward.y = 0.0f;
    const float length = glm::length(forward);

    return length > 0.0f ? forward / length : math::kWorldForward;
}

void PlayerController::crouch(CharacterController& controller, bool wanted)
{
    // Сидя под низким потолком встать нельзя: resize откажет, и он
    // останется сидеть до первого места.
    if (wanted == m_crouching || !controller.resize(wanted ? m_crouchHeight : m_standHeight)) {
        return;
    }
    m_crouching = wanted;
    onCrouchChanged.emit(m_crouching);
}

float PlayerController::gravity() const
{
    const Scene* scene = owner()->scene();
    const PhysicsWorld* physics = scene ? scene->system<PhysicsWorld>() : nullptr;

    return physics ? -physics->gravity().y * m_gravityScale : 0.0f;
}

void PlayerController::jumpAndFall(const CharacterController& controller, const Wish& wish, float deltaSeconds)
{
    // Только что прыгнул - ещё не на земле, даже если контроллер её видит.
    const bool onGround = controller.isGrounded() && m_velocity.y <= 0.0f;
    if (onGround && !m_wasGrounded) {
        onLanded.emit(-m_velocity.y);
    }
    if (onGround) {
        m_sinceGrounded = 0.0f;
        m_jumpsUsed = 0;
        m_rising = false;
    } else {
        m_sinceGrounded += deltaSeconds;
        // Сошёл с края без прыжка и опоздал: прыжок с земли потерян.
        if (m_jumpsUsed == 0 && m_sinceGrounded > m_coyoteTime) {
            m_jumpsUsed = 1;
        }
    }
    m_wasGrounded = onGround;

    if (wish.jumpPressed) {
        // Нажатие действует и в этом кадре, даже при нулевом запасе.
        m_bufferedJump = m_jumpBuffer + deltaSeconds;
    }
    const float g = gravity();
    float vertical = onGround ? 0.0f : m_velocity.y;
    if (m_bufferedJump > 0.0f && m_jumpsUsed < m_maxJumps && g > 0.0f) {
        vertical = std::sqrt(2.0f * g * m_jumpHeight);
        ++m_jumpsUsed;
        m_bufferedJump = 0.0f;
        m_rising = true;
        m_wasGrounded = false;
        onJumped.emit();
    }
    m_bufferedJump = std::max(m_bufferedJump - deltaSeconds, 0.0f);
    if (wish.jumpReleased && m_rising && vertical > 0.0f) {
        vertical *= m_jumpCut;
        m_rising = false;
    }
    // Стоит на земле и не прыгнул - вниз его ведёт контроллер.
    if (onGround && vertical <= 0.0f) {
        m_velocity.y = 0.0f;

        return;
    }
    m_velocity.y = std::max(vertical - g * deltaSeconds, -m_maxFallSpeed);
    m_rising = m_rising && m_velocity.y > 0.0f;
    // Средняя за кадр: высота прыжка точная при любой частоте кадров.
    m_fallStep = (vertical + m_velocity.y) * 0.5f;
}

void PlayerController::face(Node3D& node, float deltaSeconds, float turnInput)
{
    const Pose pose = poseOf(node.worldMatrix());
    const float yaw = yawDegreesOf(node.worldForward());
    float wanted = yaw;
    const Vec3 horizontal(m_velocity.x, 0.0f, m_velocity.z);
    if (m_moveSpace == MoveSpace::Self) {
        wanted = yaw + turnInput * m_turnSpeed * deltaSeconds;
    } else if (m_facing == FacingMode::ToMovement && glm::length(horizontal) > math::kEpsilon) {
        wanted = yawDegreesOf(horizontal);
    } else if (m_facing == FacingMode::ToCamera && cameraNode()) {
        wanted = yawDegreesOf(groundForward(node));
    }
    const float limit = m_turnSpeed * deltaSeconds;
    const float turn = std::clamp(math::wrapDegrees(wanted - yaw), -limit, limit);
    if (turn != 0.0f) {
        node.setWorldMatrix(worldWithPose(node.worldMatrix(), {pose.position, lookRotationOf(yaw + turn, 0.0f)}));
    }
}

void PlayerController::onEnterScene()
{
    if (const auto* controller = owner()->getComponent<CharacterController>()) {
        m_standHeight = controller->height();
    }
}

void PlayerController::onUpdate(float deltaSeconds)
{
    auto* node = dynamic_cast<Node3D*>(owner());
    auto* controller = owner()->getComponent<CharacterController>();
    if (!node || !controller || deltaSeconds <= 0.0f) {
        return;
    }
    const Wish wish = readWish();
    crouch(*controller, wish.crouch);
    // Путь по щелчку ведёт агент; клавиши движения его прерывают.
    auto* agent = owner()->getComponent<NavigationAgent>();
    if (m_clickToMove) {
        handleClick(deltaSeconds);
    }
    if (agent && agent->isMoving()) {
        if (glm::length(wish.move) <= math::kEpsilon) {
            m_velocity = controller->velocity();
            updateMarker(true);

            return;
        }
        agent->stop();
    }
    updateMarker(false);

    const Vec3 forward = groundForward(*node);
    const Vec3 right(-forward.z, 0.0f, forward.x);
    const bool selfSpace = m_moveSpace == MoveSpace::Self;
    Vec3 wanted = forward * wish.move.y + (selfSpace ? Vec3(0.0f) : right * wish.move.x);
    const float speed = m_crouching ? m_crouchSpeed : (isSprinting() ? m_sprintSpeed : m_walkSpeed);
    wanted *= speed;
    const float control = controller->isGrounded() ? 1.0f : m_airControl;
    const float rate = (glm::length(wanted) > 0.0f ? m_acceleration : m_deceleration) * control;
    const Vec3 horizontal = math::moveTowards(Vec3(m_velocity.x, 0.0f, m_velocity.z), wanted, rate * deltaSeconds);
    m_velocity.x = horizontal.x;
    m_velocity.z = horizontal.z;

    m_fallStep = 0.0f;
    jumpAndFall(*controller, wish, deltaSeconds);
    face(*node, deltaSeconds, selfSpace ? wish.move.x : 0.0f);
    controller->move({m_velocity.x, m_fallStep, m_velocity.z}, deltaSeconds);
}

void PlayerController::handleClick(float deltaSeconds)
{
    m_clickRepeat = std::max(m_clickRepeat - deltaSeconds, 0.0f);
    const Scene* scene = owner()->scene();
    const Input* input = m_inputEnabled && scene ? &scene->services().input() : nullptr;
    if (!input) {
        return;
    }
    const bool pressed = input->wasActionPressed(m_clickAction);
    if (!pressed && !(input->isActionDown(m_clickAction) && m_clickRepeat <= 0.0f)) {
        return;
    }
    const auto* ui = owner()->scene()->system<UiInputSystem>();
    const auto* screen = owner()->scene()->system<UiSystem>();
    const std::optional<Vec2> pointer = ui ? ui->pointer() : std::nullopt;
    if (!pointer || !screen) {
        return;
    }
    m_clickRepeat = kClickRepeatSeconds;
    moveToScreenPoint(*pointer);
}

bool PlayerController::moveToScreenPoint(const Vec2& point)
{
    Scene* scene = owner()->scene();
    const auto* camera = dynamic_cast<const Camera3D*>(cameraNode());
    if (!camera) {
        const RenderSystem* render = scene->system<RenderSystem>();
        camera = render ? render->mainCamera() : nullptr;
    }
    const auto* screen = scene->system<UiSystem>();
    PhysicsWorld* physics = scene->system<PhysicsWorld>();
    if (!camera || !screen || !physics) {
        return false;
    }
    const Camera3D::Ray ray = camera->screenRay(point, screen->screenSize());
    const auto hit = physics
                         ->raycast(ray.origin, ray.direction, camera->farPlane(), {.ignore = NodeRef{owner()->id()}});

    return hit && moveTo(hit->point);
}

bool PlayerController::moveTo(const Vec3& point)
{
    auto* agent = owner()->getComponent<NavigationAgent>();
    NavigationWorld* navigation = owner()->scene()->system<NavigationWorld>();
    if (!agent || !navigation) {
        return false;
    }
    const std::optional<Vec3> onMap = navigation->nearestPoint(point);
    if (!onMap || !agent->setDestination(*onMap)) {
        return false;
    }
    updateMarker(true);

    return true;
}

void PlayerController::updateMarker(bool moving)
{
    auto* marker = owner()->scene()->find<Node3D>(m_clickMarker);
    if (!marker) {
        return;
    }
    const auto* agent = owner()->getComponent<NavigationAgent>();
    const bool shown = moving && agent && agent->isMoving();
    if (shown) {
        marker->setWorldPosition(agent->destination());
    }
    if (marker->active() != shown) {
        marker->setActive(shown);
    }
}

} // namespace yqlora
