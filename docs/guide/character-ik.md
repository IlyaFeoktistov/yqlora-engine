# A character that walks on stairs

[Русская версия](character-ik.ru.md)

A character whose feet stand on every step of a staircase, who follows
the player with their eyes, reaches for things, and falls limp when hit
hard - with the ready IK components and a ragdoll, on the skeleton of any
model. How it works inside is in the
[animation architecture](../architecture/animation.md#skeletons-and-ik-done).

It starts where [animating a door](animation.md#6-a-character-with-bones)
ends: a model with bones under a node with a `CharacterController`, a
`PlayerController` and a `CharacterAnimator`.

## 1. Feet on the steps

An animation of walking is made on flat ground. On stairs the controller
walks up the steps (lower than its `stepHeight`), but the feet of the
animation hang in the air or sink into a step. `FootIK` fixes that:

1. Build stairs: blockout boxes 0.15 m high, each 0.4 m deeper than the
   previous one, with colliders.
2. Select the character's node (the one with the `CharacterController`)
   and add `FootIK`.
3. From the scene tree drag the bones of the model into its fields:
   `leftFoot` and `rightFoot` - the foot bones, `hips` - the pelvis bone,
   the parent of both thighs. A foot's parent must be the shin and the
   shin's parent the thigh: each leg is a limb of two bones.
4. In Play walk onto the stairs: each foot stands on its own step, the
   hips go down so the lower foot reaches, and on a slope the feet turn to
   the ground.

The fields tune it:

- `rayHeight` - from how high above a foot the ray down starts: the
  highest step a foot can find. `maxDrop` - how far below the character's
  level a foot may go.
- `smoothing` - how fast the feet and the hips follow the ground, per
  second: lower is softer, higher sticks to every edge.
- `layers` - which layers are ground. The character's own colliders are
  never hit.
- `alignToSlope` - turn the feet to the slope; off for shoes that should
  stay level.
- `weight` - 0 is the animation as it is, 1 is the full correction.

In a jump (the controller is not on the ground) the legs go back to the
animation smoothly, and land on the ground again.

## 2. Eyes that follow

1. Put another copy of the model into the scene with the `Idle` animation
   in `autoplay` of its `AnimationPlayer`.
2. Add `LookAtIK` to its root. In `bones` add the bones from the back to
   the head: `Spine`, `Chest`, `Neck`, `Head`. The turn is shared among
   them, so the whole upper body turns, not only the neck.
3. Drag the player's head node into `target`.
4. `maxAngle` is the limit from the animated pose: with 80 degrees the
   character looks over the shoulder and no further, as a person would.
   `forward` is the axis of the head bone that looks forward (`-Z` by
   default; a model from another program may need `+Z` or `+Y`).

## 3. A hand that reaches

`TwoBoneIK` pulls the end of a limb (a hand, a foot) to a target:

1. Add `TwoBoneIK` to the character and drag the hand bone into `end`.
   The forearm and the shoulder above it are found by themselves.
2. Drag the thing to reach into `target`: a door handle, a ball, a
   ledge.
3. The elbow bends toward `pole`: an empty `Node3D` behind and to the
   side of the elbow. Without a pole the elbow bends the way the
   animation has it.
4. `alignEnd` also turns the hand as the target is turned: a hand on a
   handle grips it, not just touches.

A target farther than the arm stretches it straight toward the target.
For a hand that reaches only when the player is near, change `weight`
from a script, from 0 to 1 over half a second.

## 4. A gun that aims

`AimIK` turns the arm so a held thing points at a target: `bones` - the
shoulder, the forearm and the hand, `pointer` - a node at the muzzle (its
`-Z` is the barrel), `target` - what to aim at. With `LookAtIK` on the
same character, the head looks where the gun points.

## 5. A tail or a cable

`ChainIK` pulls a chain of any length: a tail, a tentacle, a hanging
cable. `bones` lists the links from the root to the end, the last one is
the tip that reaches the `target`. `maxBend` is the largest angle between
two neighbouring links: 30 to 40 degrees keep a cable from folding.

The links do not need a model: nested `Node3D` with blockout boxes are a
chain as well.

## 6. A ragdoll

1. Select the root of the model and add `Ragdoll`. Its `parts` are
   filled at once: a capsule or a box per bone, fitted to the vertices of
   the mesh, 70 kg in total. "Parts from the skeleton" in the inspector
   builds them again after the mass is changed. In Play, Gizmos >
   Physics: colliders shows the bodies.
2. Each part can be tuned: the shape and its size, the mass, `swing` and
   `twist` - how far the joint turns from the pose of the model.
3. `mode`:
   - `Animated` - the bodies follow the animation: they push others, and
     rays hit an arm or a leg;
   - `Powered` - the body is held in the pose of the animation by
     muscles (`stiffness`, `damping`, `maxTorque`): a hit pushes a part
     aside and it comes back;
   - `Limp` - no muscles: the body falls.

A shot that pushes the part it hits, and drops the character when the
health is out:

`Shooter.hpp`:

```cpp
#pragma once

#include <yqlora/scripting/Script.hpp>

class Shooter : public yqlora::Script {
public:
    YQLORA_SCRIPT(Shooter)

    float impulse = 30.0f;  // N*s
    float damage = 25.0f;
    float range = 100.0f;   // m

    YQLORA_FIELDS(field("impulse", &Shooter::impulse), field("damage", &Shooter::damage), field("range", &Shooter::range))

    void onUpdate(float delta) override;
};
```

`Shooter.cpp`:

```cpp
#include "Shooter.hpp"

#include <yqlora/animation/Ragdoll.hpp>
#include <yqlora/gameplay/Health.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

YQLORA_REGISTER_SCRIPT(Shooter);

void Shooter::onUpdate(float)
{
    if (!input().wasActionPressed("fire")) {
        return;
    }
    const yqlora::Vec3 origin = node3D().worldPosition();
    const yqlora::Vec3 forward = node3D().worldForward();
    const auto hit = physics().raycast(origin, forward, range);
    if (!hit) {
        return;
    }
    yqlora::Node* target = scene().find(hit->node);
    auto* ragdoll = target ? target->getComponent<yqlora::Ragdoll>() : nullptr;
    // A part of a ragdoll is reported as its node with the part number.
    if (!ragdoll || hit->link == yqlora::kNoLink) {
        return;
    }
    ragdoll->addImpulse(hit->link, forward * impulse, hit->point);
    if (auto* health = target->getComponent<yqlora::Health>()) {
        health->damage(damage, yqlora::NodeRef{node().id()});
        if (health->isDead()) {
            ragdoll->setMode(yqlora::RagdollMode::Limp);
        }
    }
}
```

Put `Shooter` on the camera, the action `fire` into the input map, and a
`Health` beside the `Ragdoll` of the target. In `Animated` a shot only
hits (the bones stay with the animation), in `Powered` the part flinches
and comes back; `Limp` keeps the speed of the moment, so a running
character falls forward.

## What else

- **Order in a frame**: the animation writes the pose, IK corrects it,
  then the ragdoll takes it as the target of its bodies. A script in
  `onLateUpdate` sees the final pose of the bones.
- **The animation yard** of the showcase (the portal at the west wall of
  the village) has all of it: the stairs, a watcher that follows you, a
  dummy reaching for a floating ball, a cable after a lure, a dummy with
  muscles under a swinging ball, and a sleeper falling off a crate.
- **From code**: every field of these components is read and changed by
  scripts; the ragdoll also has `partOf(bone)`, `partPosition(part)`,
  `partVelocity(part)` and the collision events `onCollisionEnter`,
  `onCollisionStay`, `onCollisionExit` with the part in `link`.
