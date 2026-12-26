# An enemy that patrols and chases

[Русская версия](enemy-ai.ru.md)

A guard who walks between two posts, notices the player in front of them
(slower at the edge of the eye), runs at them and punches, searches the
place where the player was last seen, turns to a noise, and goes back to
the round when nothing is left. How it works inside is in the
[AI architecture](../architecture/ai.md).

It starts where [characters that walk around obstacles](navigation.md)
end: a level with a baked navigation map and a character with a
`CharacterController`, a `CharacterAnimator` and a `NavigationAgent`.

## 1. The tree

1. In **Files** choose **Create > Behaviour tree**, name it `Guard`. A new
   tree is a sequence with one wait.
2. Select the guard's node and add a `BehaviorAgent`; drop `Guard.ybehavior`
   into its `tree`. The panel **Behaviour tree** (a tab next to Files)
   shows the tree of the selected agent.
3. Add blackboard keys in the panel: `postA` and `postB` (`Vector3`, the
   points of the round, typed in), `target` (`Node`), `lastSeen` and
   `heard` (`Vector3`).

A tree runs `tickRate` (10) times a second; walking and turning are smooth
anyway: they happen every frame.

## 2. The round

Change the root to a `Selector` (delete the sequence, **Add root**): a
selector tries its children from the first every tick, so the branches
above take over the round the moment they can. Its last child is the
round, a `Sequence`:

- `MoveTo` with `target` = `postA`, `Wait` 2 seconds,
- `MoveTo` with `target` = `postB`, `Wait` 2 seconds.

Drag nodes with the mouse: onto a node that takes children to put them
inside, onto another to put them before it. Press Play: the guard walks
the round.

## 3. Eyes

1. Add `Perception` to the guard: `sightRange`, `sightAngle` (the whole
   cone), `eyeOffset` (the height of the eyes). Set its `targetKey` to
   `target` and `lastKnownKey` to `lastSeen`.
2. Add `Perceivable` to the player: that is what characters look at.
3. In **Project settings > AI** add the factions `Guards` and `Player` and
   set them `Hostile` in the table. Put `Guards` into the guard's
   `faction` and `Player` into the player's.
4. Turn on **Gizmos > AI: sight cones, targets, memory and noises**: the
   cone of the guard, a yellow ray while it is noticing, red when it has
   noticed.

## 4. The chase

Above the round, as the first child of the selector, add a `Condition`
with `key` = `target`, `test` = `IsTrue`, and under it a `Sequence`:

- `MoveTo` with `target` = `target` (it follows the player as they move),
- `Cooldown` 1 second with a `CallMethod` under it: `component` - the
  script of the guard, `method` - its `punch`.

The condition is checked every tick: when the player is out of sight,
the chase stops at once and the selector goes on.

## 5. Searching and hearing

Between the chase and the round add two more branches:

- `Condition` `lastSeen` `IsTrue` > `Sequence`: `MoveTo` `lastSeen`,
  `Wait` 3 seconds (looking around), `SetValue` `lastSeen` = `0 0 0`.
  Perception writes the place only while it sees the player, so once
  cleared it stays clear until the next meeting.
- `Condition` `heard` `IsTrue` > `Sequence`: `LookAt` `heard`, `MoveTo`
  `heard`, `SetValue` `heard` = `0 0 0`; set `heardKey` of the
  `Perception` to `heard`.

A noise comes from code: a step, a shot, a thrown stone.

`StoneThrow.cpp` (in its `onCollision`):

```cpp
ai().noise(node3D().worldPosition(), 12.0f, {node().id()});
```

It is heard 12 metres away, half as far through a wall (`wallDamping`).

## 6. Your own leaf

When `CallMethod` is not enough, a leaf is a class of the game:

`InReach.cpp`:

```cpp
#include <yqlora/ai/BehaviorLeaves.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <glm/geometric.hpp>

// Succeeds when the target is within reach.
class InReach : public yqlora::BehaviorLeaf {
public:
    YQLORA_TYPE(InReach, yqlora::BehaviorLeaf)

    std::string target;
    float reach = 1.2f;

    YQLORA_FIELDS(field("target", &InReach::target, PropertyHint::BlackboardKey), field("reach", &InReach::reach))

protected:
    yqlora::BehaviorStatus tick(yqlora::BehaviorContext& context) override
    {
        const auto goal = yqlora::behavior::targetPosition(context, target);
        const auto* self = dynamic_cast<const yqlora::Node3D*>(&context.node);
        if (!goal || !self || glm::length(*goal - self->worldPosition()) > reach) {
            return yqlora::BehaviorStatus::Failure;
        }

        return yqlora::BehaviorStatus::Success;
    }
};

YQLORA_REGISTER_BEHAVIOR_NODE(InReach).description("Succeeds when the target is within reach");
```

After the build it is in the menu of the panel under **Leaves**, with its
fields. A node whose type is not loaded (the module did not build) is red
in the panel, stays in the file and fails while the game runs.

## 7. Watching it think

In Play select the guard: the panel lights the running branch in blue and
the last result of every node in green or red, and shows its blackboard
as it is now.

## What else

- **The showcase**: the second boxing ring of the workshop, with a dummy
  that keeps inside the ring and punches back, and the AI yard behind a
  door of the village: stealth past guards and dummies following a carrot.
- **From code**: `blackboard().get/set`, `restart`, `setPaused`,
  `runningNode()` of `BehaviorAgent`, `onTreeFinished`; `visibleTargets()`,
  `canSee`, `lastKnownPosition`, `attitudeTo` of `Perception` and its
  events `onSeen`, `onLost`, `onHeard`.
