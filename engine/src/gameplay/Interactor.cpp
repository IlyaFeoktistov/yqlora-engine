#include "yqlora/gameplay/Interactor.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/gameplay/Interactable.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/physics/Collider.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <limits>

namespace yqlora {

Interactable* interactableOf(Node& node)
{
    for (Node* current = &node; current; current = current->parent()) {
        for (Interactable* item : current->getComponents<Interactable>()) {
            if (item->activeAndEnabled()) {
                return item;
            }
        }
    }

    return nullptr;
}

void Interactor::setDistance(float meters)
{
    m_distance = std::max(meters, 0.0f);
}

void Interactor::setConeAngle(float degrees)
{
    m_coneAngle = std::clamp(degrees, 0.0f, 180.0f);
}

std::optional<Interactor::Ray> Interactor::lookRay() const
{
    const Scene* scene = owner()->scene();
    if (!scene) {
        return std::nullopt;
    }
    const Node3D* camera = nullptr;
    if (m_camera.id != 0) {
        camera = scene->find<Node3D>(m_camera);
    } else if (const RenderSystem* render = scene->system<RenderSystem>()) {
        camera = render->mainCamera();
    }
    if (!camera) {
        return std::nullopt;
    }

    return Ray{camera->worldPosition(), camera->worldForward()};
}

Interactable* Interactor::pickLook() const
{
    Scene* scene = owner()->scene();
    PhysicsWorld* physics = scene ? scene->system<PhysicsWorld>() : nullptr;
    const auto ray = lookRay();
    if (!physics || !ray) {
        return nullptr;
    }
    // Тело самого игрока луч не видит: камера от третьего лица смотрит сквозь него.
    const QueryFilter filter{.mask = m_layers, .includeTriggers = true, .ignore = NodeRef{owner()->id()}};
    const auto hit = physics->raycast(ray->origin, ray->direction, m_distance, filter);
    Node* node = hit ? scene->find(hit->node) : nullptr;

    return node ? interactableOf(*node) : nullptr;
}

Interactable* Interactor::pickNearby() const
{
    Scene* scene = owner()->scene();
    PhysicsWorld* physics = scene ? scene->system<PhysicsWorld>() : nullptr;
    const auto* self = dynamic_cast<const Node3D*>(owner());
    if (!physics || !self) {
        return nullptr;
    }
    const Vec3 origin = self->worldPosition();
    const Vec3 forward = self->worldForward();
    const float minCos = std::cos(glm::radians(m_coneAngle));
    const QueryFilter filter{.mask = m_layers, .includeTriggers = true, .ignore = NodeRef{owner()->id()}};
    Interactable* best = nullptr;
    float bestDistance = std::numeric_limits<float>::max();
    for (const ComponentRef<Collider>& ref : physics->overlapSphere(origin, m_distance, filter)) {
        Collider* collider = scene->find(ref);
        Interactable* item = collider ? interactableOf(*collider->owner()) : nullptr;
        const auto* itemNode = item ? dynamic_cast<const Node3D*>(item->owner()) : nullptr;
        if (!itemNode) {
            continue;
        }
        const Vec3 offset = itemNode->worldPosition() - origin;
        const float length = glm::length(offset);
        // Предмет вплотную - в любом направлении.
        const bool inCone = length < math::kEpsilon || glm::dot(offset / length, forward) >= minCos;
        if (inCone && length < bestDistance) {
            best = item;
            bestDistance = length;
        }
    }

    return best;
}

Interactable* Interactor::pick() const
{
    return m_mode == InteractMode::Look ? pickLook() : pickNearby();
}

Interactable* Interactor::currentItem() const
{
    const Scene* scene = owner()->scene();
    Node* node = scene ? scene->find(m_current) : nullptr;
    if (!node) {
        return nullptr;
    }
    for (Interactable* item : node->getComponents<Interactable>()) {
        if (item->activeAndEnabled()) {
            return item;
        }
    }

    return nullptr;
}

void Interactor::focus(Interactable* item)
{
    Interactable* previous = currentItem();
    const NodeRef next = item ? NodeRef{item->owner()->id()} : NodeRef{};
    if (next == m_current && previous == item) {
        return;
    }
    m_held = 0.0f;
    m_holdDone = false;
    if (previous) {
        previous->setFocused(false);
    }
    m_current = next;
    if (item) {
        item->setFocused(true);
    }
    onFocusChanged.emit(m_current);
}

void Interactor::readInput(Interactable& item, float deltaSeconds)
{
    const Scene* scene = owner()->scene();
    if (!m_inputEnabled || !scene) {
        return;
    }
    const Input& input = scene->services().input();
    if (item.holdTime() <= 0.0f) {
        if (input.wasActionPressed(m_interactAction)) {
            item.interact(NodeRef{owner()->id()});
        }

        return;
    }
    if (!input.isActionDown(m_interactAction)) {
        m_held = 0.0f;
        m_holdDone = false;
        item.setHoldProgress(0.0f);

        return;
    }
    if (m_holdDone) {
        return;
    }
    m_held += deltaSeconds;
    item.setHoldProgress(m_held / item.holdTime());
    if (m_held >= item.holdTime()) {
        m_holdDone = true;
        item.interact(NodeRef{owner()->id()});
    }
}

void Interactor::onUpdate(float deltaSeconds)
{
    focus(pick());
    if (Interactable* item = currentItem()) {
        readInput(*item, deltaSeconds);
    }
}

void Interactor::onDisable()
{
    focus(nullptr);
}

void Interactor::interact()
{
    if (Interactable* item = currentItem()) {
        item->interact(NodeRef{owner()->id()});
    }
}

} // namespace yqlora
