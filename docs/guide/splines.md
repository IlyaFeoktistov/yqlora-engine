# A road and a train

[Русская версия](splines.ru.md)

A spline is a smooth curve through points: a train and a camera ride it, a
road lies along it, fence posts stand along it and sparks fly from it. How
it works inside is in the [architecture of splines](../architecture/splines.md).

## 1. The curve

1. Right-click in the scene tree: "Create > Spline". The node lands where
   the scene view looks, with a curve of three points.
2. A selected node shows the curve and the handles of the points. Drag a
   point: it goes along the surface under the cursor (the ground, a slope),
   and past the surfaces horizontally at its height; with Ctrl - by the
   grid.
3. Ctrl and a click on the curve inserts a new point there without changing
   the shape. Delete removes the selected point. Every edit is undone in
   one step.
4. A point's `tangent`: Auto - the curve passes smoothly through the
   neighbours, Linear - straight to the next point (two such points make a
   straight segment), Free - tangents are set by hand. A point with own
   tangents has two handles: out and in; drag one and the other mirrors it,
   with Alt - it does not.
5. `roll` is the roll at the point, degrees: a banked road, tilted rails
   before a turn. `closed` joins the curve into a loop.

## 2. A road

1. Add a `MeshRenderer` and a `SplineMesh` to the node of the spline.
2. Into `sourceMesh` put a piece of road: a mesh that runs along its -Z
   axis (X sideways, Y up). The built-in `cube` with `scale` (6, 0.2, 4) is
   enough: a slab 6 m wide, 0.2 m thick, in 4 m pieces. Your own piece with
   markings and kerbs comes from a model.
3. `mode`: Repeat lays pieces one after another, each slightly squeezed or
   stretched to fit the length; Stretch lays one piece over the whole
   length (a pipe, a cable). The road bends with the curve and tilts with
   its roll.
4. To drive on the road, add a `MeshCollider` with `source` Renderer.

Edit the spline and the road rebuilds at once, in the editor too.

## 3. A fence

Add a `SplineScatter` to the node of the spline: a post into `prefab`,
`spacing` is the step in metres. `alignToCurve` turns the posts along the
curve, `randomOffset` and `randomYawDegrees` knock them about a little, so
the row does not look ruled; `seed` keeps that mess the same. The posts are
made by code: they are not in the scene tree and not in the scene file, and
a click on a post in the scene view selects the node of the spline.

## 4. A train

1. Make the rails a closed spline (`closed`).
2. Add a `PathMover` to the train: the spline of the rails into `spline`,
   `mode` Loop, `timing` Speed, `speed` in metres per second, `rotate` on.
3. The train stops at the control points (stations) for `wait` seconds and
   rides the curve between them at an even speed, facing forward and
   tilted with the rails. With a kinematic `RigidBody` it carries those
   standing on the platform.

## 5. A camera on a track

A `FollowCamera` with a `track` - a spline - rides it like a camera dolly:
it stands at the point of the track nearest to the offset place from the
target and looks at the target. That is how a run along a wall or a ride
down a corridor is filmed.

## 6. Sparks along a wire

In a particle effect choose the `Spline` shape of the `Shape` module and
put the emitter on a node with a spline: particles are born evenly along
the whole curve and fly along its up.

## 7. From code

```cpp
#pragma once

#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/Script.hpp>
#include <yqlora/splines/Spline.hpp>

// A ball rolls along a spline at its own speed and turns along it.
class Roller : public yqlora::Script {
public:
    YQLORA_SCRIPT(Roller)

    yqlora::ComponentRef<yqlora::Spline> track;
    float speed = 3.0f;

    YQLORA_FIELDS(field("track", &Roller::track), field("speed", &Roller::speed))

    void onUpdate(float deltaSeconds) override
    {
        const auto* spline = scene().find(track);
        if (!spline) {
            return;
        }
        m_distance += speed * deltaSeconds;
        const yqlora::Pose frame = spline->frameAt(m_distance);
        node3D().setWorldPosition(frame.position);
        node3D().transform().setRotation(frame.rotation);
    }

private:
    float m_distance = 0.0f;
};
```

`length()` is the length in metres, `pointAt`, `tangentAt`, `upAt` and
`frameAt` - the point, direction, up and the whole frame at a distance from
the start (a closed spline goes round), `nearestDistance(point)` - where
along the curve the place nearest to a point is (a player at the edge of
the road, someone chasing the train).
