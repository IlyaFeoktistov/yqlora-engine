# Splines

[Русская версия](splines.ru.md)

Smooth curves placed in a scene: paths for movers and cameras, roads,
rails, rivers, fences and cables built along them.

Status marks: see [README](README.md).

## Decisions

- **A `Spline` component** **[done]** on a `Node3D`
  (`yqlora/splines/Spline.hpp`): control points in the node's axes, each
  with its tangent (`SplineTangent`: `Auto` - Catmull-Rom through the
  neighbours, `Linear` - straight to the neighbour, `Free` - own in and out
  tangents) and a roll angle, closed or open. A segment is a cubic Hermite
  curve with the tangents of its points (`math::hermite`, the same as
  `Curve`). Queries are in the world: the curve is sampled into a table by
  arc length (32 samples per segment, lengths by 5-point Gauss-Legendre
  quadrature of the speed) when the points or the node change, and a
  distance is turned into a place on a segment by Newton steps on the arc
  length, so equal steps of distance are equal steps along the curve. The
  frame along the curve is rotation minimizing (double reflection, Wang et
  al. 2008), so a cart on a loop does not spin by itself; a closed spline
  spreads the leftover twist over its length, and the roll of the points
  turns the frame around the curve, smoothly between them.
  `nearestDistance(point)` finds the nearest piece of the table and refines
  on the curve by golden-section search.
- **What other parts take from it** **[done]**: position, tangent, up (from
  the roll) and the frame at a distance. `PathMover` with `spline` stops at
  the control points and rides the curve between them at an even speed
  (`Speed` is metres of arc), with `rotate` faces along it with its roll;
  `Loop` on a closed spline goes round through the seam, on an open one
  back along the curve. Time left over past a stop goes into the next
  segment when there is no wait, so a mover passes points at the same speed
  at any frame rate. `FollowCamera` with a `track` stands at the point of
  the track nearest to its offset place (a camera dolly); the dolly of an
  animation timeline is its rig with a `track`. The particle shape
  `Spline` spawns along the spline on the emitter's node, evenly by length,
  along the up of its frame.
- **Built along a spline** **[done]**: `SplineMesh` (on the node of the
  spline, with a `MeshRenderer`) lays a source mesh along the curve - a
  road, a rail, a pipe: the mesh, scaled by `scale` along its axes (the
  width of a road), runs along its -Z axis (X sideways, Y up)
  and its vertices bend with the frame of the spline and its roll
  (`bendAlongSpline`, normals and tangents follow the stretch); `Repeat`
  lays a whole number of copies, each squeezed or stretched to fit,
  `Stretch` one copy over the whole length. The result is a run-time mesh
  drawn instead of the renderer's mesh, as a blockout shape, and a
  `MeshCollider` with source `Renderer` collides with it. `SplineScatter`
  places a prefab at a `spacing` from `startOffset` (fence posts, lamps,
  trees along a road), turned along the curve or upright, with a random
  offset in the curve's axes and a random yaw from a `seed`; its instances
  are generated nodes (`Node::generated`), not saved. Both rebuild when the
  spline changes (`Spline::onChanged`) or their settings do, in the editor
  too.
- **Editing in the viewport** **[done]**: `SplineGizmo` draws the curve
  of the selected node and handles of its points and, at `Free` points,
  of their tangents (at a third of the tangent, where a Bezier control
  point would be). A point is dragged along the surface under the cursor
  (snapping to the ground by a ray), past surfaces horizontally at its
  height, by the grid with Ctrl; a tangent handle makes the point `Free`,
  the in tangent mirrors the out one unless Alt. Ctrl and a click on the
  curve inserts a point without changing the shape
  (`editor::insertPointOnCurve`: the Hermite segment is split exactly, the
  tangents around become `Free` with the same values), Delete removes the
  selected point; every edit is one step of the history. "Create > Spline"
  in the scene tree puts a spline of three points where the viewport
  looks.

## Where the engine ends and the game begins

The engine gives the curve, the queries, the movers along it and the
meshes and prefabs built along it. Which roads and rails a game has and
what moves along them is the game.

## From code

- `Spline` **[done]**: `points`, `setPoints`, `closed`, `length()`,
  `distanceAtFraction`, `pointAt`, `tangentAt`, `upAt`, `frameAt` (by
  distance), `nearestDistance`, `insertPoint`, `removePoint`,
  `outTangentOf`, `inTangentOf`, `localPointOn`.
- `SplineMesh`, `SplineScatter`: every property, `rebuild()`.

## Phases (a commit per phase)

### SP.1 The curve and queries [done]

- `Spline`, segments, the arc length table, the queries.
- Tests: `pointAt(length)` is the last point; equal steps of distance give
  equal chord lengths within a tolerance on a curved spline;
  `nearestDistance` of a point on the curve returns its distance; a closed
  spline continues smoothly over its first point.

### SP.2 Movers and cameras along a spline [done]

- `PathMover` with a spline source, `FollowCamera` along a spline, the
  `Spline` shape of particles.
- Tests: a mover keeps its speed along a curved spline; a particle shape
  on a spline puts particles on the curve.

### SP.3 Meshes and prefabs along a spline [done]

- `SplineMesh` (repeat, stretch) and `SplineScatter`, the collider source.
- Tests: a straight unit mesh repeated along a 10 m spline makes 10
  copies; bent vertices stay on the side of the curve they were on;
  scattered prefabs are a spacing apart.

### SP.4 Editor and documents [done]

- Handles, inserting and deleting points, ground snap, the gizmo; this
  file (marks [done]), the guide "A road and a train", README.
- Tests (logic without the interface): inserting a point on the curve does
  not change its shape; moving a handle is undone.
