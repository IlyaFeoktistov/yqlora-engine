# Splines

[Русская версия](splines.ru.md)

Smooth curves placed in a scene: paths for movers and cameras, roads,
rails, rivers, fences and cables built along them.

Status marks: see [README](README.md).

## Decisions [planned]

- **A `Spline` component** on a `Node3D`: control points in the node's
  axes, each with its tangents (`Auto`, `Linear`, `Free` as the keys of
  `Curve`) and a roll angle, closed or open. The curve is a Catmull-Rom
  or Bezier segment chain; it is sampled once into a table by arc length
  when it changes, so `pointAt(distance)` moves at an even speed and
  `nearestDistance(point)` finds where something is along it.
- **What other parts take from it**: position, tangent, up (from the
  roll) and the frame at a distance or a share. `PathMover` gets a
  `spline` source beside its points, `FollowCamera` and the camera dolly
  of the timeline follow a spline, particles get a `Spline` shape.
- **Built along a spline**: `SplineMesh` repeats or stretches a mesh along
  the curve (a road, a rail, a pipe; the mesh bends in the vertex data of
  a run-time mesh, see blockout), `SplineScatter` places prefabs at a
  spacing (fence posts, lamps, trees along a road), each with optional
  random offset; both rebuild when the spline or their settings change and
  can feed a `MeshCollider` (source `Renderer`).
- **Editing in the viewport**: points as handles, tangents as handles at
  their ends, insert a point by a click on the curve with Ctrl, delete
  with Delete, snap to the ground by a ray; the curve and its frames are
  drawn as a gizmo; all edits in the history.

## Where the engine ends and the game begins

The engine gives the curve, the queries, the movers along it and the
meshes and prefabs built along it. Which roads and rails a game has and
what moves along them is the game.

## From code

- `Spline`: points, `length()`, `pointAt`, `tangentAt`, `frameAt` (by
  distance or share), `nearestDistance`, `insertPoint`, `removePoint`.
- `SplineMesh`, `SplineScatter`: every property, `rebuild()`.

## Phases (a commit per phase)

### SP.1 The curve and queries

- `Spline`, segments, the arc length table, the queries.
- Tests: `pointAt(length)` is the last point; equal steps of distance give
  equal chord lengths within a tolerance on a curved spline;
  `nearestDistance` of a point on the curve returns its distance; a closed
  spline continues smoothly over its first point.

### SP.2 Movers and cameras along a spline

- `PathMover` with a spline source, `FollowCamera` along a spline, the
  `Spline` shape of particles.
- Tests: a mover keeps its speed along a curved spline; a particle shape
  on a spline puts particles on the curve.

### SP.3 Meshes and prefabs along a spline

- `SplineMesh` (repeat, stretch) and `SplineScatter`, the collider source.
- Tests: a straight unit mesh repeated along a 10 m spline makes 10
  copies; bent vertices stay on the side of the curve they were on;
  scattered prefabs are a spacing apart.

### SP.4 Editor and documents

- Handles, inserting and deleting points, ground snap, the gizmo; this
  file (marks [done]), the guide "A road and a train", README.
- Tests (logic without the interface): inserting a point on the curve does
  not change its shape; moving a handle is undone.
