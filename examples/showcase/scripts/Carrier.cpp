#include "Carrier.hpp"

#include <yqlora/gameplay/Interactable.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <glm/geometric.hpp>

namespace {

constexpr const char* kFireAction = "Fire";
constexpr const char* kInteractAction = "Interact";
// Предел скорости, с которой тело догоняет точку удержания, м/с: иначе
// прижатое к стене тело разгоняется и пробивает её.
constexpr float kMaxFollowSpeed = 15.0f;
// Доля поворота тела, которая гасится за шаг: тело в руках не крутится.
constexpr float kSpinDamping = 0.8f;

} // namespace

void Carrier::toggle(yqlora::NodeRef body)
{
    if (m_handledFrame == time().frame()) {
        return;
    }
    m_handledFrame = time().frame();
    if (m_held.id != 0) {
        release();

        return;
    }
    auto* node = scene().find(body);
    auto* rigid = node ? node->getComponent<yqlora::RigidBody>() : nullptr;
    if (!rigid || rigid->motion() != yqlora::BodyMotion::Dynamic) {
        return;
    }
    m_held = body;
    m_heldGravity = rigid->gravityScale();
    rigid->setGravityScale(0.0f);
}

void Carrier::release()
{
    auto* node = scene().find(m_held);
    if (auto* rigid = node ? node->getComponent<yqlora::RigidBody>() : nullptr) {
        rigid->setGravityScale(m_heldGravity);
    }
    m_held = {};
}

void Carrier::throwHeld()
{
    auto* node = scene().find(m_held);
    auto* rigid = node ? node->getComponent<yqlora::RigidBody>() : nullptr;
    const auto* view = dynamic_cast<const yqlora::Node3D*>(scene().find(camera));
    release();
    if (rigid && view) {
        rigid->setVelocity(view->worldForward() * throwSpeed);
    }
}

void Carrier::onUpdate(float /*deltaSeconds*/)
{
    if (m_held.id == 0 || m_handledFrame == time().frame()) {
        return;
    }
    if (input().wasActionPressed(kFireAction)) {
        throwHeld();
    } else if (input().wasActionPressed(kInteractAction)) {
        // Тело в руках может быть дальше, чем достаёт Interactor.
        m_handledFrame = time().frame();
        release();
    }
}

void Carrier::onFixedUpdate(float stepSeconds)
{
    auto* body = dynamic_cast<yqlora::Node3D*>(scene().find(m_held));
    const auto* view = dynamic_cast<const yqlora::Node3D*>(scene().find(camera));
    const yqlora::Node3D* self = &node3D();
    if (!body || !view) {
        m_held = {};

        return;
    }
    auto* rigid = body->getComponent<yqlora::RigidBody>();
    if (!rigid) {
        m_held = {};

        return;
    }
    yqlora::Vec3 forward = view->worldForward();
    forward.y = 0.0f;
    forward = glm::length(forward) > 0.0f ? glm::normalize(forward) : yqlora::Vec3(0.0f, 0.0f, -1.0f);
    const yqlora::Vec3 hold = self->worldPosition() + yqlora::Vec3(0.0f, holdHeight, 0.0f) + forward * holdDistance;
    yqlora::Vec3 velocity = (hold - body->worldPosition()) / stepSeconds;
    if (glm::length(velocity) > kMaxFollowSpeed) {
        velocity = glm::normalize(velocity) * kMaxFollowSpeed;
    }
    rigid->setVelocity(velocity);
    rigid->setAngularVelocity(rigid->angularVelocity() * (1.0f - kSpinDamping));
}

void Carrier::onDisable()
{
    release();
}

YQLORA_REGISTER_SCRIPT(Carrier)
    .requiresNode<yqlora::Node3D>()
    .method("toggle", &Carrier::toggle, {{"body"}})
    .method("release", &Carrier::release)
    .method("throwHeld", &Carrier::throwHeld);

namespace {

// Тело, которое можно поднять: клавиша взаимодействия у его Interactable
// отдаёт его Carrier того, кто взаимодействовал.
class Carriable : public yqlora::Script {
public:
    YQLORA_SCRIPT(Carriable)

protected:
    void onStart() override
    {
        auto* item = node().getComponent<yqlora::Interactable>();
        if (!item) {
            return;
        }
        item->onInteract
            .connect(
                *this,
                [this](yqlora::NodeRef who) {
                    yqlora::Node* picker = scene().find(who);
                    if (auto* carrier = picker ? picker->getComponent<Carrier>() : nullptr) {
                        carrier->toggle({node().id()});
                    }
                }
            )
            .release();
    }
};

YQLORA_REGISTER_SCRIPT(Carriable)
    .requiresNode<yqlora::Node3D>()
    .requiresComponent<yqlora::Interactable>()
    .requiresComponent<yqlora::RigidBody>();

} // namespace
