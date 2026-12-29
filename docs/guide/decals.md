# Bullet holes and dirt

[Русская версия](decals.ru.md)

A decal is a picture projected onto surfaces: a bullet hole, a dirt patch,
a scorch mark, a puddle, road marking, a poster on a wall. It goes into the
surface before lighting, so light, shadows and bounced light see it as part
of the wall. How it works inside is in the
[architecture of decals](../architecture/decals.md).

## 1. A patch on a wall

1. Point the scene view at a wall. Right-click in the scene tree: "Create >
   Decal". The node lands on the point of the wall under the view and faces
   into it; it has a dark patch at once - the built-in material
   `Default Decal`.
2. A selected decal shows its box and an arrow: the decal projects along
   the arrow (the -Z axis of the node) onto everything inside the box.
   `size` is the size of the picture (x, y) and how deep it reaches (z);
   move, rotate and scale the node like any other.
3. `opacity` is the opacity. `angleFade` fades the decal on surfaces turned
   away from the projection, so a patch does not stretch along the side of
   a wall as a streak; 0 - the decal lies on everything in the box.
4. `layers` are the layers of objects it lies on: clear the layer of
   characters, and blood on the floor does not end up on the player's
   legs. `priority` says which one is on top when decals overlap.

## 2. Your own picture

1. In Files: "Create > Decal Material". The material starts as a copy of
   `Default Decal` on the built-in `Decal` shader.
2. Put maps into it: `baseColorMap` - colour, its alpha is where the decal
   is (coverage); `normalMap` - dents and scratches; `ormMap` - roughness
   (G) and metallic (B); `emissionMap` with `emissionIntensity` - glow (a
   glowing sign).
3. The `affects*` fields say what the decal changes under it:
   `affectsColor`, `affectsNormal`, `affectsRoughness`, `affectsMetallic`
   (0..1). Drag the material into the `material` field of the decal.

## 3. A puddle: only gloss

A puddle does not change the colour of the floor, it only makes it smooth:
a decal material with `affectsColor` 0, `affectsNormal` 0,
`affectsRoughness` 1 and `roughness` 0.05; the alpha of `baseColorMap`
gives the shape of the puddle. The floor under it starts reflecting the
sky and the lamps, and its colour and pattern stay.

## 4. Bullet holes from code

Bullet holes are many and short-lived: they come from a pool without
nodes, `decals().spawn`. A script on the player's camera:

```cpp
#pragma once

#include <yqlora/input/Input.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/render/DecalSystem.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/Script.hpp>

class Gun : public yqlora::Script {
public:
    YQLORA_SCRIPT(Gun)

    yqlora::Ref<yqlora::MaterialAsset> hole;  // drop the decal material of a hole here

    YQLORA_FIELDS(field("hole", &Gun::hole))

    void onUpdate(float /*deltaSeconds*/) override
    {
        if (!input().wasActionPressed("Fire")) {
            return;
        }
        const yqlora::Node3D& camera = node3D();
        const auto hit = physics().raycast(camera.worldPosition(), camera.worldForward(), kRange);
        if (!hit) {
            return;
        }
        // The hole rides on what was hit (a crate) and goes away with it.
        auto* target = dynamic_cast<yqlora::Node3D*>(scene().find(hit->node));
        decals().spawn(
            hole,
            hit->point,
            hit->normal,
            yqlora::Vec3(kHoleSize, kHoleSize, kHoleDepth),
            kHoleSeconds,
            {.angleDegrees = m_turn, .attachTo = target}
        );
        // Every hole is turned differently: identical holes are seen at once.
        m_turn += kTurnStep;
    }

private:
    static constexpr float kRange = 100.0f;
    static constexpr float kHoleSize = 0.08f;
    static constexpr float kHoleDepth = 0.1f;
    static constexpr float kHoleSeconds = 30.0f;
    static constexpr float kTurnStep = 137.0f;

    float m_turn = 0.0f;
};
```

A hole lives the given seconds and fades at the end of its life; 0 seconds
- until it is pushed out. At most `maxDecals` holes of "Project Settings >
Graphics" live at once (256 by default): beyond that the oldest fade out
first. `spawn` returns a handle: `decals().remove(handle)`,
`decals().alive(handle)`; `decals().clear()` removes every hole (a new
round). A decal node has `fadeOut(seconds)`: it fades over game time and
switches off (the puddle dried up).

## 5. Drops leave marks

Particles leave decals by themselves: put a material into `decal` of the
`Collision` module of an effect. Every hit of a particle places a pool
decal on the hit point along the surface normal: `decalSize` is its side,
`decalLifetime` how long it lives, `decalChance` the share of hits that
leave one, and `decalsPerSecond` keeps a downpour from covering everything
with marks. This is how blood spray stays on a wall and welding sparks on
the floor.

## 6. Your own decal shader

In Files: "Create > Decal Shader" makes a shader from the template with
`#include <yqlora/decal.glsl>`. It writes one function - the surface of the
decal at a point of the picture:

```glsl
DecalSurface decalSurface(vec2 uv)
{
    DecalSurface surface = defaultDecalSurface();
    float fromCenter = length(uv - vec2(0.5)) * 2.0;
    surface.baseColor = material.color.rgb;
    surface.mask = 1.0 - smoothstep(0.7, 1.0, fromCenter);
    return surface;
}
```

The function does not run every frame: the engine bakes it when the
material or its textures change, so a decal made by code costs no more than
a decal from a picture. The engine reads the `affects*` and
`emissionIntensity` fields from the material itself.

## 7. How many decals

Up to 8192 decals fit in a frame (beyond that the most important by
`priority` stay, then the nearest to the camera), and there is no limit
per object: a floor under hundreds of marks shows every one. A pixel only
checks the decals near it, so many decals spread over a level cost about
as much as a few. Still decals cost the processor nothing between frames:
the engine lays them out once and again only when a decal moves, grows
or appears.

Pool decals (`spawn`, particle hits) replace earlier ones of the same
material closer than half their side, so a burst into one spot leaves one
fresh mark, not a pile. Pass `replaceShare = 0` in the options (or set
`decalReplaceShare` to 0 in the `Collision` module) to let marks pile up,
for example blood.
