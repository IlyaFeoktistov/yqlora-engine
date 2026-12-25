#include "yqlora/scene/SceneTypes.hpp"

#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/ExecutionOrderSettings.hpp"
#include "yqlora/scene/LayerSettings.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/PrefabPool.hpp"
#include "yqlora/scene/SceneFileKeys.hpp"
#include "yqlora/scene/SceneRequests.hpp"
#include "yqlora/scene/TimeSettings.hpp"
#include "yqlora/scene/Timer.hpp"
#include "yqlora/scene/TimerSystem.hpp"
#include "yqlora/scene/Transform3D.hpp"
#include "yqlora/scene/TransformSystem3D.hpp"

namespace yqlora {

namespace {

// Предел ползунка длительности таймера в инспекторе: час; из кода - любая.
constexpr float kMaxTimerSeconds = 3600.0f;
// Предел ползунка размера пула в инспекторе; из кода - любой.
constexpr int kMaxPoolSize = 1000;

} // namespace

void registerSceneTypes(TypeRegistry& registry)
{
    registry.registerNode<Node>()
        .property(scene_keys::kNameProperty, &Node::name, &Node::setName)
        .property("active", &Node::active, &Node::setActive)
        .property("layer", &Node::layer, &Node::setLayer, PropertyHint::Layer)
        .property("groups", &Node::groups, &Node::setGroups)
        .method("findChild", &Node::findChild, {{"name"}})
        .method("find", &Node::find, {{"path"}})
        .method("isInGroup", &Node::isInGroup, {{"group"}});

    registry.registerComponent<Component>().property("enabled", &Component::enabled, &Component::setEnabled);

    registry.registerNode<Node3D>()
        .method("worldPosition", &Node3D::worldPosition)
        .method("setWorldPosition", &Node3D::setWorldPosition, {{"position"}})
        .method("toWorld", &Node3D::toWorld, {{"localPoint"}})
        .method("toLocal", &Node3D::toLocal, {{"worldPoint"}})
        .method("worldForward", &Node3D::worldForward)
        .method("worldRight", &Node3D::worldRight)
        .method("worldUp", &Node3D::worldUp);

    registry.registerComponent<Transform3D>()
        .property("position", &Transform3D::position, &Transform3D::setPosition)
        .property("rotation", &Transform3D::rotationDegrees, &Transform3D::setRotationDegrees, PropertyHint::Angle)
        .property("scale", &Transform3D::scale, &Transform3D::setScale)
        .property("quaternion", &Transform3D::quaternion, &Transform3D::setQuaternion, PropertyHint::Quaternion)
        .notShown()
        .notSaved()
        .method("lookAt", &Transform3D::lookAt, {{"target"}, {"up", math::kWorldUp}});

    registry.registerSystem<SceneSystem>();
    registry.registerSystem<TransformSystem3D>();
    registry.registerSystem<TimerSystem>();
    registry.registerSystem<SceneRequests>();
    registry.registerComponent<Timer>()
        .category(std::string(categories::kLogic))
        .property("duration", &Timer::duration)
        .range(0.0f, kMaxTimerSeconds)
        .property("repeat", &Timer::repeat)
        .property("autostart", &Timer::autostart)
        .property("unscaled", &Timer::unscaled)
        .event("onTimeout", &Timer::onTimeout)
        .method("start", &Timer::start)
        .method("stop", &Timer::stop)
        .method("running", &Timer::running)
        .method("remaining", &Timer::remaining);
    registry.registerComponent<PrefabPool>()
        .category(std::string(categories::kLogic))
        .guide(std::string(guides::kPrefabs))
        .property("prefab", &PrefabPool::prefab)
        .property("size", &PrefabPool::size)
        .range(0, kMaxPoolSize)
        .property("whenEmpty", &PrefabPool::whenEmpty)
        .method("acquire", static_cast<Node* (PrefabPool::*)(const NodeRef&)>(&PrefabPool::acquire), {{"parent"}})
        .method("release", static_cast<bool (PrefabPool::*)(const NodeRef&)>(&PrefabPool::release), {{"node"}})
        .method("available", &PrefabPool::available)
        .method("total", &PrefabPool::total);

    registry.registerSettings<ExecutionOrderSettings>("execution_order")
        .property("entries", &ExecutionOrderSettings::entries);

    registry.registerSettings<LayerSettings>("layers")
        .property("names", &LayerSettings::names, &LayerSettings::setNames, PropertyHint::LayerNames);

    registry.registerSettings<TimeSettings>("time")
        .property("fixedStep", &TimeSettings::fixedStep, &TimeSettings::setFixedStep)
        .property("maxFrame", &TimeSettings::maxFrame, &TimeSettings::setMaxFrame);
}

} // namespace yqlora
