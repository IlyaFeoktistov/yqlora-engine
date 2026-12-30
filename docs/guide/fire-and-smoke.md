# Fire and smoke

[Русская версия](fire-and-smoke.ru.md)

A campfire with flames, smoke and sparks, a burst of sparks on a hit and
rain that splashes on the ground - with particle effects and no code of
your own until you want it. How particles work inside is in the
[particles architecture](../architecture/particles.md).

## 1. The first effect

1. In Files: "Create > Particle effect", name it `Flames`. The new effect
   already flies: emission, a cone, start values and fading out.
2. Add a node to the scene and a `ParticleEmitter` to it (the "Effects"
   shelf); drag `Flames` into its `effect` field.
3. Select the node: the particles play right in the scene view. The panel
   at the bottom left restarts, pauses, changes the speed and shows how
   many particles live; the blue box is the bounds of the particles.
4. Press Play: the emitter plays from the start of the game
   (`playOnStart`).

An effect is white soft circles by default. For your own picture, drag a
texture into the effect's `texture` field: no material needed.

## 2. Flames

Select `Flames` in Files and tune it in the inspector:

1. **Start values** (`Start`): `lifetime` - Range 0.6 to 1.2, `speed` -
   Range 0.5 to 1.5, `size` - Range 0.3 to 0.6. Range makes every particle
   a little different.
2. **Shape**: `Cone`, `radius` 0.2, `angle` 10: flames go up in a narrow
   column.
3. **Colour over lifetime**: a gradient from yellow through orange to dark
   red, and opacity from 1 to 0 (double click above the bar adds an
   opacity key, below it a colour key).
4. **Size over lifetime**: a curve from 1 down to 0.3 - a flame narrows to
   its tip (double click on the graph adds a key, drag moves it).
5. The effect's `material` - `Particle Additive`: the light of flames adds
   up and glows over the dark.

## 3. Smoke

1. A second effect `Smoke`, on a child node of the fire a little higher.
2. `material` - `Particle Lit`: smoke is lit by the sun and the lights and
   gets shadows.
3. `Start`: `lifetime` 3 to 5, `speed` 0.3 to 0.6, `size` 0.5 to 1,
   `color` grey with opacity 0.5.
4. Add **Gravity** with `scale` -0.05: smoke rises slowly by itself.
   **Drag** 0.5 slows it, **Velocity over lifetime** with `x` Range -0.3 to
   0.3 makes it drift.
5. **Size over lifetime** from 0.5 to 2: smoke spreads as it rises.
6. The effect's `space` - `World`: carried by a moving node, smoke stays
   behind it like a trail.
7. Add **Noise**: `strength` 0.5, frequency of its own noise 0.5 - smoke
   billows in swirls half a metre wide. `scroll` (0, 0.5, 0) lifts the
   pattern of swirls with the smoke. With many fires in a scene, make one
   noise file (Create resource > Noise) and put it into the `noise` field
   of every smoke effect: editing one file changes them all.

## 4. Sparks on a hit

1. An effect `Sparks`: `loop` off, `duration` 0.5, **Emission** `rate` 0
   with a burst of 30 at time 0.
2. `Shape` - `Hemisphere`; `Start` `speed` 3 to 6, `lifetime` 0.3 to 0.6,
   `size` 0.05; **Gravity** 1; `render` - `StretchedBillboard` with
   `stretch` 0.05: sparks are streaks along their flight.
3. `material` - `Particle Additive`.
4. From a script, play it where something hits: put the emitter with
   `playOnStart` off on the hit object and call `play()`, or `emit(30)`
   for a burst without the cycle.

```cpp
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/physics/Collision.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scripting/Script.hpp>

// On the hit object, beside its RigidBody and the sparks emitter.
class SparksOnHit : public yqlora::Script {
public:
    YQLORA_SCRIPT(SparksOnHit)

    void onStart() override
    {
        auto* body = node().getComponent<yqlora::RigidBody>();
        auto* sparks = node().getComponent<yqlora::ParticleEmitter>();
        if (!body || !sparks) {
            return;
        }
        body->onCollisionEnter.connect(*this, [sparks](const yqlora::Collision& /*hit*/) {
            sparks->emit(30);
        });
    }
};
```

## 5. Rain that splashes

1. An effect `Rain`: `Shape` - `Box` 20 x 0.1 x 20 high above the player,
   **Emission** `rate` 500, `Start` `speed` 0 and **Gravity** 2, `size`
   0.03, `render` - `StretchedBillboard`.
2. Add **Collision**: `mode` - `World` (drops hit the colliders of the
   level) and `lifetimeLoss` 1 - a drop dies when it hits.
3. An effect `Splash`: a burst of 4, `Shape` `Hemisphere`, short `lifetime`.
4. Add **Sub emitter** to `Rain`: `effect` - `Splash`, `event` -
   `Collision`: every drop that hits the ground splashes.

For a floor alone, `mode` `Planes` with one plane is cheaper than rays
into the world.

## Your own look

A material of your own shader is for a look the built-in ones do not
give: "Create > Particle shader" makes a shader from the template with
`#include <yqlora/particles.glsl>`; `vColor` is the colour from the
modules, `vLife` the share of life, `vUv0` the texture coordinates (with
the frames of a sprite sheet). Make a material with it and put it into
the effect's `material`.
