#include "yqlora/scripting/Script.hpp"

#include "yqlora/ai/AiWorld.hpp"
#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/render/DecalSystem.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/SaveData.hpp"
#include "yqlora/debug/DebugDraw.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/navigation/NavigationWorld.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/NodeTree.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/SceneRequests.hpp"
#include "yqlora/wind/WindSystem.hpp"

#include <cassert>

namespace yqlora {

Node& Script::node() const
{
    assert(owner() && "Script::node: the script is not on a node");

    return *owner();
}

Scene& Script::scene() const
{
    Scene* scene = node().scene();
    assert(scene && "Script::scene: the node is not in a scene");

    return *scene;
}

Node3D& Script::node3D() const
{
    auto* spatial = dynamic_cast<Node3D*>(&node());
    assert(spatial && "Script::node3D: the node of the script is not a Node3D");

    return *spatial;
}

Transform3D& Script::transform() const
{
    return node3D().transform();
}

const Input& Script::input() const
{
    return scene().services().input();
}

const Cursor& Script::cursor() const
{
    return scene().services().cursor();
}

Display& Script::display() const
{
    return scene().services().display();
}

GraphicsChoice& Script::graphics() const
{
    return scene().services().graphics();
}

InputBindings& Script::inputBindings() const
{
    return scene().services().inputBindings();
}

GameLanguage& Script::language() const
{
    return scene().services().language();
}

std::string Script::tr(std::string_view key) const
{
    return language().translate(key);
}

SceneRequests& Script::scenes() const
{
    SceneRequests* requests = scene().system<SceneRequests>();
    assert(requests && "scenes: SceneRequests is registered with the engine types");

    return *requests;
}

SaveData& Script::saveData() const
{
    return scene().services().saveData();
}

const GameTime& Script::time() const
{
    return scene().time();
}

Timers Script::timers()
{
    TimerSystem* system = scene().system<TimerSystem>();
    assert(system && "timers: TimerSystem is registered with the engine types");

    return Timers(*system, *this);
}

PhysicsWorld& Script::physics() const
{
    PhysicsWorld* world = scene().system<PhysicsWorld>();
    assert(world && "physics: PhysicsWorld is registered with the engine types");

    return *world;
}

AiWorld& Script::ai() const
{
    AiWorld* world = scene().system<AiWorld>();
    assert(world && "ai: AiWorld is registered with the engine types");

    return *world;
}

NavigationWorld& Script::navigation() const
{
    NavigationWorld* world = scene().system<NavigationWorld>();
    assert(world && "navigation: NavigationWorld is registered with the engine types");

    return *world;
}

DecalSystem& Script::decals() const
{
    DecalSystem* system = scene().system<DecalSystem>();
    assert(system && "decals: DecalSystem is registered with the engine types");

    return *system;
}

AudioWorld& Script::audio() const
{
    AudioWorld* world = scene().system<AudioWorld>();
    assert(world && "audio: AudioWorld is registered with the engine types");

    return *world;
}

DebugDraw& Script::debugDraw() const
{
    DebugDraw* draw = scene().system<DebugDraw>();
    assert(draw && "debugDraw: DebugDraw is registered with the engine types");

    return *draw;
}

WindSystem& Script::wind() const
{
    WindSystem* system = scene().system<WindSystem>();
    assert(system && "wind: WindSystem is registered with the engine types");

    return *system;
}

Node* Script::findNode(std::string_view name) const
{
    Node* root = scene().root();

    return root ? findNodeByName(*root, name) : nullptr;
}

} // namespace yqlora
