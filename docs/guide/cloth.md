# Cloth and ropes

[Русская версия](cloth.ru.md)

Flags, curtains, capes, sails and soft ropes that hang, collide with
bodies and characters and sway in the wind. Here: a flag on a pole, the
pin brush, presets, a cape on a character with a coarse simulation mesh, a
rope between posts that can be cut, and the speed budget. How it works
inside is in the [cloth architecture](../architecture/cloth.md).

## 1. A flag on a pole

1. Make a node with a plane mesh: "Create > Mesh > Plane grid (water)" (it has
   64 x 64 cells; a flag is fine with your own grid of 10-20 cells). Stand
   it up and stretch it to the size of the flag.
2. Add the **Cloth** component (the "Physics" section). In the edited
   scene the cloth is just its mesh; the soft body exists only in the game
   and in the preview.
3. Set `cull` to `None` in the flag's material: cloth is seen from both
   sides.
4. Turn on "Paint pinning" in the cloth's inspector and stroke the edge at
   the pole: pinned particles turn red. A stroke is one undo step; `[` and
   `]` change the brush size, Esc turns it off.
5. Press "Simulate": the cloth sags right in the edited scene, and the
   scene does not change. "Reset" starts again; changing the selection or
   Play stops the preview.

A brush weight of 0 pins, 1 frees. A weight in between keeps the particle
no farther than `weight * pinDistance` from its place: that is how the
corner of a sail moves on a line.

## 2. Presets

The "Preset" list in the inspector sets stiffness, mass, air and
iterations for a kind of cloth in one undo step: a **Flag** is light and
flaps lively, a **Curtain** is heavier and limp, a **Cape** is dense, a
**Sail** keeps its shape and catches the wind, a **Net** has no shear or
bend and the wind goes through its cells. Afterwards these are ordinary
values: change them as you like. A preset does not touch pinning or
meshes.

## 3. Wind and air

Cloth feels the [wind](wind.md) without any setup: add a wind zone and the
flag rises. At 10 m/s it stands nearly horizontal.

- `dragCoefficient` is how much the air brakes the cloth across it, about 1.
- `liftCoefficient` is the lift sideways from the flow: more makes a flag
  flap livelier.
- `windInfluence` is the share of the wind the cloth feels; 0 feels none,
  but air drag stays (a cape lifts when running).

The "Physics: cloth and rope particles" channel in the "Gizmos" menu shows
the particles, the pinned ones red, and arrows of the acceleration from
the air.

## 4. A cape on a character

1. The detailed cape is drawn, a coarse one is simulated: make a second
   mesh of the same cape with a few hundred vertices in a modelling
   program, in the same axes, and set it as `simMesh`. The gizmo shows it
   as wires.
2. Pin the particles at the shoulders with the brush. To make them follow
   the character rather than the cape's node, pin them from code to the
   shoulder bone or node: `cloth.pin(vertex, NodeRef{shoulders.id()})`.
3. Turn off `collideWithCharacters` if the cape is worn by the one it
   would collide with, and put the character's body colliders on a layer
   the cape collides with (`collisionLayers`).

The binding of the detailed mesh to the coarse one is computed once per
pair of meshes and kept outside the scene: ten identical capes compute it
once.

## 5. A rope between posts

1. "Create > Rope" in the scene tree: give the start and end as numbers or
   with the "Pick" button by a click in the scene view. A "Slack" of 0.1
   makes the rope a tenth longer than the distance, so it sags.
2. A pinned end over a body follows that body: a rope on a swinging
   lantern swings with it.
3. The tube is coloured by the material of the rope node's `MeshRenderer`;
   `sides` is the sides around, `radius` the thickness.

To cut the rope: `rope.setPinEnd(false)`, and the end falls. A rope hangs
and wraps; to lift loads you need a [body chain](physics.md) or a
`DistanceJoint`.

## 6. From code

```cpp
// A shot tears the flag off its pole: the particles at the pole go free.
void FlagTarget::onHit()
{
    for (int vertex : m_poleVertices) {
        m_cloth->unpin(vertex);
    }
    m_cloth->addImpulse(m_hitPoint, m_shotDirection * 2.0f, 0.5f);
}

// The ship jumped through a portal: the sail comes along without stretching.
void Ship::arrive(const Vec3& exit)
{
    node3D().setWorldPosition(exit);
    m_sail->teleport();
}

// The load at the end of the rope.
const Vec3 hook = m_rope->point(1.0f);
```

Cloth contacts are not reported as events: if the game needs to know what
touched a curtain, it asks `overlap` with the curtain's layer.

## 7. The speed budget

Many cloths in a scene are cheap because the far ones run slower:

- nearer than `simulateDistance` (30 m) to the main camera - all
  `iterations`;
- up to `reducedDistance` (80 m) and off screen - `reducedIterations`;
- farther the cloth freezes and rides with its node in its last pose;
- `maxVertices` per cloth and `clothBudget` in the "Physics" section of
  the project settings (particles of all cloths at once): over the budget
  the farthest ones freeze.

`cloth.frozen()` and `cloth.activeIterations()` tell what the cloth is
doing now.
