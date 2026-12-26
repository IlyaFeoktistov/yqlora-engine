# Characters that walk around obstacles

[Русская версия](navigation.ru.md)

Characters that find their way across a level: around walls and each
other, up a ladder, down off a ledge, away from a swamp, around a crate
someone has just put in the way - and a player who walks where you click.
How it works inside is in the
[navigation architecture](../architecture/navigation.md).

## 1. A map

Characters walk a navigation map: the surface they can stand on, baked
from the level.

1. Add a `NavigationRegion3D` node and put the level under it: the floor,
   the walls, the stairs. Only static colliders are baked (what a
   character can stand on); a mesh without a collider is not walked.
2. Its fields are the size of the agent the map is for: `agentRadius`,
   `agentHeight`, `maxSlope`, `stepHeight` (by default a character with the
   default `CharacterController`).
3. Press **Bake navigation** in the inspector of the region. It bakes in
   the background; the file `<scene> Navigation.ynavmesh` appears next to
   the scene and goes into `map`. Bake again after changing the level.
4. Turn on **Gizmos > Navigation: baked maps** in the scene view: the map
   is drawn over the floor, the borders brighter. A wall keeps the map at
   the agent radius from it.

## 2. A character that walks

1. Put a character under a node with a `CharacterController` (the crash
   test dummy of the showcase or your model) and add a `CharacterAnimator`
   for walking.
2. Add a `NavigationAgent` to the same node: `speed` (the speed the walk
   was recorded at keeps the feet from sliding), `acceleration`,
   `turnSpeed`, `radius` for walking around others.
3. Tell it where to go from a script:

`Patrol.cpp`:

```cpp
#include <yqlora/navigation/NavigationAgent.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <vector>

class Patrol : public yqlora::Script {
public:
    YQLORA_SCRIPT(Patrol)

    std::vector<yqlora::NodeRef> waypoints;

    YQLORA_FIELDS(field("waypoints", &Patrol::waypoints))

protected:
    void onUpdate(float) override
    {
        auto* agent = node().getComponent<yqlora::NavigationAgent>();
        if (!agent || waypoints.empty() || agent->isMoving()) {
            return;
        }
        // Arrived (or just started): on to the next point.
        if (const auto* point = scene().find<yqlora::Node3D>(waypoints[m_next])) {
            agent->setDestination(point->worldPosition());
        }
        m_next = (m_next + 1) % waypoints.size();
    }

private:
    std::size_t m_next = 0;
};

YQLORA_REGISTER_SCRIPT(Patrol);
```

Drop a few empty nodes into `waypoints`, press Play: the character walks
between them. **Gizmos > Navigation: agents, paths and velocities** shows
its path. Two characters coming towards each other in a narrow corridor
step aside and pass. `onArrived`, `onNoPath` (no way there) and `onStuck`
(something the map does not know blocks it) are events for scripts and the
inspector.

## 3. Places that cost more

A path may be shorter through a swamp, and still go around it.

1. In **Project settings > Navigation** add an area `Swamp` with the cost
   5: a way through it counts five times longer. Its colour is the colour
   of the gizmo.
2. Add a `NavigationSurface` to the swamp (a node with a collider) and
   pick `Swamp` in `area`. Bake again.
3. A character that does not care about mud sets its own cost in
   `areaCosts` of its agent, and one that must not enter turns `walkable`
   off there.

## 4. A ladder and a jump

Recast does not join a floor to a ledge a metre up. A `NavigationLink3D`
does:

1. Add a `NavigationLink3D` at the foot of the ladder, inside the region.
   `end` is the other end in the axes of the node: on top of the ledge.
2. `kind`: `Climb` for a ladder (straight up at `speed`), `Jump` for a jump
   (an arc `jumpHeight` above the straight line).
3. A jump down that is not a jump up: turn `bidirectional` off. Bake
   again: the gizmo draws the link as its arc.

A character whose path goes through the link climbs or jumps it by
itself.

## 5. A crate in the way

Something that moves - a crate, a door, a cart - is a `NavigationObstacle`:
it cuts a hole of its `size` (turned with its node) in the map while the
game runs, without baking. Add one to the crate prefab: the player carries
the crate into a corridor, and the paths turn aside; when it is taken away,
they come back.

## 6. Walking by a click

1. Add a `NavigationAgent` to the player node, next to its
   `PlayerController`.
2. Turn on `clickToMove` of the controller; `clickAction` is the input
   action of the click. The cursor has to be visible: set `cursor` of the
   player's `InputContext` to `Visible` (a top down camera is the usual
   view).
3. `clickMarker` is a node put at the target and shown while the player
   walks there. A movement key interrupts the click path.

From code: `moveTo(point)` and `moveToScreenPoint(point)` of the
`PlayerController`; `Camera3D::screenRay` and `worldToScreen` turn a point
of the screen into a ray and back.

## What else

- **The showcase**: the paths room (the portal at the east wall of the
  village) has all of it - groups passing in a corridor, a climber, a
  swamp, a crate to carry and a corner walked by a click; from there a
  portal leads to the strategy room, where a frame selects units and the
  right mouse button sends them through a maze, up a tower and onto low
  platforms.
- **Queries from code**: `navigation().findPath(from, to)` gives the
  corners of a path, `nearestPoint(point)` the nearest point of a map,
  `raycast(from, to)` where a straight walk would stop.
