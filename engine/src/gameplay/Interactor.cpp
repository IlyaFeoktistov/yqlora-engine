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

const Node3D* Interactor::cameraNode() const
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

std::optional<Interactor::Ray> Interactor::lookRay() const
{
    const Node3D* camera = cameraNode();
    if (!camera) {
        return std::nullopt;
    }

    return Ray{camera->worldPosition(), camera->worldForward()};
}

std::optional<Interactor::Sphere> Interactor::aheadSphere() const
{
    const Node3D* camera = cameraNode();
    const auto* self = dynamic_cast<const Node3D*>(owner());
    if (!camera || !self) {
        return std::nullopt;
    }
    // Наклон камеры не в счёт: от третьего лица она смотрит сверху вниз, и
    // сфера ушла бы в пол.
    Vec3 forward = camera->worldForward();
    forward -= math::kWorldUp * glm::dot(forward, math::kWorldUp);
    const float length = glm::length(forward);
    if (length < math::kEpsilon) {
        return std::nullopt;
    }
    const float radius = m_distance * 0.5f;

    return Sphere{self->worldPosition() + forward / length * radius, radius};
}

Interactable* Interactor::pickLook() const
{
    Scene* scene = owner()->scene();
    PhysicsWorld* physics = scene ? scene->system<PhysicsWorld>() : nullptr;
    const auto ray = lookRay();
    if (!physics || !ray) {
        return nullptr;
    }
    // Дальность - от игрока, а не от камеры: камера от третьего лица висит
    // за ним, и луч до предмета перед игроком длиннее distance.
    const auto* self = dynamic_cast<const Node3D*>(owner());
    const Vec3 reachFrom = self ? self->worldPosition() : ray->origin;
    const float rayLength = m_distance + glm::length(reachFrom - ray->origin);
    // Тело самого игрока луч не видит: камера от третьего лица смотрит сквозь него.
    const QueryFilter filter{.mask = m_layers, .includeTriggers = true, .ignore = NodeRef{owner()->id()}};
    for (const RaycastHit& hit : physics->raycastAll(ray->origin, ray->direction, rayLength, filter)) {
        Node* node = scene->find(hit.node);
        if (Interactable* item = node ? interactableOf(*node) : nullptr) {
            return glm::length(hit.point - reachFrom) <= m_distance ? item : nullptr;
        }
        // Зоны-триггеры (подсказки, урон) прозрачны для взгляда, стены - нет.
        const Collider* collider = scene->find(hit.collider);
        if (!collider || !collider->isTrigger()) {
            return nullptr;
        }
    }

    return nullptr;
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

Interactable* Interactor::pickAhead() const
{
    Scene* scene = owner()->scene();
    PhysicsWorld* physics = scene ? scene->system<PhysicsWorld>() : nullptr;
    const auto sphere = aheadSphere();
    if (!physics || !sphere) {
        return nullptr;
    }
    const QueryFilter filter{.mask = m_layers, .includeTriggers = true, .ignore = NodeRef{owner()->id()}};
    Interactable* best = nullptr;
    float bestDistance = std::numeric_limits<float>::max();
    for (const ComponentRef<Collider>& ref : physics->overlapSphere(sphere->center, sphere->radius, filter)) {
        Collider* collider = scene->find(ref);
        Interactable* item = collider ? interactableOf(*collider->owner()) : nullptr;
        const auto* itemNode = item ? dynamic_cast<const Node3D*>(item->owner()) : nullptr;
        if (!itemNode) {
            continue;
        }
        const float length = glm::length(itemNode->worldPosition() - sphere->center);
        if (length < bestDistance) {
            best = item;
            bestDistance = length;
        }
    }

    return best;
}

Interactable* Interactor::pick() const
{
    switch (m_mode) {
    case InteractMode::Look: return pickLook();
    case InteractMode::Nearby: return pickNearby();
    case InteractMode::Ahead: return pickAhead();
    }

    return nullptr;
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
