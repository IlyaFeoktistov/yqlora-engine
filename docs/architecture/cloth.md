# Cloth and ropes

[Русская версия](cloth.ru.md)

Flags, curtains, capes, awnings, sails, nets and soft ropes that hang,
collide with bodies and characters and blow in the wind, fast enough for
many of them in a game scene.

## Decisions

- **Jolt soft bodies** [done]. Jolt (already in the build) simulates soft bodies
  with edge, bend and volume constraints in its own threads, collides them
  with rigid bodies and the character's inner body, and lets vertices be
  kinematic (pinned) and moved each step. The engine adds what a game needs
  on top: pinning, wind, the bound to the render mesh and the budget of
  speed below. No simulation of our own. A soft body exists only in a
  running scene; in the edited one the cloth is its mesh as it is.
- **Particles are welded render vertices** [done]. Render vertices at the
  same place (a UV seam, a hard edge) are one particle, or the cloth would
  come apart along the seam. Particles go in the order their vertices
  first appear in the mesh, so a mesh always gives the same order: pin
  weights and anchors are kept by it, and the API numbers vertices by it.
  A particle weighs a third of the area of its triangles (in the world,
  with the node's scale) times `massPerArea`.
- **Bending by distance** [done]: a bend constraint is a distance across
  a vertex (Jolt's `EBendType::Distance`), not the angle between two
  triangles. Jolt's angle bending pumps energy into a cloth folded over a
  sharp edge (a tablecloth on a box), and it never comes to rest.
- **Stiffness to compliance** [done]: a stiffness from 0 to 1 becomes
  Jolt's compliance by a power between 1e-2 m/N (0) and 1e-7 m/N (just
  below 1), because a cloth looks different with the order of its
  compliance, not with the value; a stretch stiffness of 1 is compliance 0.
  A shear or bend stiffness of 0 means no such constraints at all. Long
  range attachments (Jolt's LRA) to the nearest pinned vertex keep a
  hanging cloth from stretching with few iterations: a vertex is no
  farther than its distance over the cloth times 1.01, and a cloth soft
  to stretching (stiffness 0) up to twice that.
- **Two meshes** [planned, CL.3]. The simulation runs on a coarse mesh (`simMesh`, a few
  hundred vertices); the render mesh (any detail) is bound to it once:
  each render vertex keeps the triangle of the sim mesh nearest to it, its
  barycentric coordinates and its offset along the normal. Each frame the
  render vertices are placed from the sim triangles. So a detailed cape
  costs the simulation of a simple one. Without a `simMesh` the render
  mesh is simulated itself (a flag, a towel). The binding is computed when
  the meshes change and kept in the cache, not in the scene.
- **The drawn mesh is made by code** [done]. The moved render mesh is a
  run-time mesh (see [blockout](blockout.md#decisions-planned-after-cameras))
  that `Cloth` sets on its `MeshRenderer` in a running scene and takes
  back when it leaves; the renderer draws it as any mesh. Each frame its
  vertices are placed between the particles of the last two steps (in the
  node's axes), with smooth normals over the particle triangles, tangents
  from the UVs and new bounds; a cloth that sleeps with its node in place
  is not written. A run-time mesh that changed keeps its GPU copy when
  the indices and the vertex count stay: its vertices go round
  `kFramesInFlight` dynamic RHI buffers, a new revision is written into
  the one no frame in flight draws from, instead of making buffers again
  (`GpuMeshCache`).
- **Pinning is per-vertex weights** [done]. A weight 0 is pinned (it
  follows its anchor, kinematic in Jolt), 1 is free, a weight `w` between
  them keeps the vertex within `w * pinDistance` of its place at the
  anchor (Jolt's skinned constraints with a max distance), as closely as
  the solver converges: with 8 iterations a heavy cloth below can pull it
  a quarter farther, with 32 a few percent. The weights are painted with
  a brush in the editor and kept in the component. An anchor is the
  cloth's node (a flag on a pole) or another node per group of vertices (a
  cape pinned to the shoulders of a character that is moved by animation
  later). The anchors are the joints of the soft body's skinning: before
  each step they are skinned at their nodes' current places, so a moved
  anchor moves its pinned vertices in the same step and wakes a sleeping
  cloth; a vertex is bound at the place it has when the body is built.
- **Wind** [planned, CL.2] from [wind](wind.md): before each simulation step the force on
  a face is `0.5 * airDensity * dragCoefficient * area * (vRel . n) *
  |vRel . n|` along its normal, where `vRel` is the wind minus the face's
  velocity, plus a lift part by `liftCoefficient` across it; it is shared
  among the face's vertices as a change of their velocities (Jolt lets the
  vertices of a soft body be changed between steps). Air drag works
  without wind too (a cape lifts when running). `airDensity` is a
  setting of the Physics section, 1.225 kg/m3 by default.
- **The budget of speed** [planned, CL.2].
  - `maxVertices` per cloth and a project limit (`Physics.clothBudget`) of
    simulated vertices in the scene; over it, the farthest cloths freeze.
  - **By distance**: within `simulateDistance` a cloth runs with its
    `iterations`; up to `reducedDistance` with `reducedIterations`
    (Jolt's iteration count is per soft body); farther it freezes: its
    soft body is deactivated and the drawn mesh keeps its last pose,
    moved rigidly with the node. Distances are to the main camera and have
    a hysteresis, so a cloth on the border does not switch every frame.
  - **Off screen** a cloth runs with `reducedIterations`.
  - **Sleep**: Jolt's own sleep of a soft body that stopped; wind wakes it.
  - GPU simulation is Jolt's (its compute backends, off in the build now)
    and comes later behind the same component.
- **Ropes are cloth with one line** [planned, CL.3]. `Rope` is a soft body of a line of
  vertices with edge and bend constraints, drawn as a tube (a run-time
  mesh with `radius` and `sides`). Two
  ends can be pinned to nodes or bodies. A rope that must pull bodies hard
  (a crane, a tow) is a [body chain](physics.md#body-chains-done)
  or `DistanceJoint`; a soft rope hangs and wraps, it does not lift a truck.

## Cloth (`Cloth`)

On a `Node3D` with a `MeshRenderer` (`requiresComponent`); the source is
the renderer's `mesh`.

- `pinWeights` (painted; past the end of the list vertices are free) and
  `anchors` (groups of vertices and the node each follows) [done], both
  hidden in the inspector; `pinDistance` (the slack of weights between 0
  and 1) [done]. `simMesh` (empty means the render mesh) [planned, CL.3].
- Material of the cloth [done]: `stretchStiffness`, `shearStiffness`,
  `bendStiffness` (0 to 1, see above), `massPerArea` (kg per square
  metre), `damping` (the share of speed lost per second), `material` (friction
  and restitution; empty means the project default; Jolt combines a soft
  body contact without parts, so the other body gives the material of its
  first convex shape),
  `thickness` (the collision radius of vertices). `selfCollision`
  [planned]: Jolt's soft bodies do not collide with themselves.
- Air [planned, CL.2]: `dragCoefficient`, `liftCoefficient`,
  `windInfluence`.
- Budget: `iterations` [done]; `reducedIterations`, `simulateDistance`,
  `reducedDistance`, `maxVertices` [planned, CL.2].
- `collisionLayers` (the layers it collides with, on top of the project's
  layer matrix) and `collideWithCharacters` [done]: Jolt asks the soft
  body contact listener of the world about each body a cloth meets.
- **Presets** [planned, CL.4]: "Flag", "Curtain", "Cape", "Sail", "Net" set the fields
  above at creation; afterwards they are ordinary values.

## Rope (`Rope`) [planned, CL.3]

- `length`, `segments`, `radius`, `sides`, a material, the start and end
  anchors (a node, a body, or free), `stretchStiffness`, `bendStiffness`,
  `mass` per metre, the air fields of `Cloth`, the budget fields.
- "Create > Rope" between two picked points, like "Create > Chain".

## From code

- [done] All properties above; `pin(vertex, node)` (an empty node or the
  cloth's own is the cloth's node), `unpin(vertex)`, `pinWeight` and
  `setPinWeight` (tearing a flag off its pole, cutting a rope's end; a
  change rebuilds the soft body and keeps its particles);
  `addImpulse(position, impulse, radius)` (a hit on a curtain);
  `teleport()` (the cloth jumps with its node and does not drag across
  the world); `vertexPosition(i)` and `vertexCount()` (after the last
  step; 0 outside a running scene).
- [planned, CL.3] `Rope::point(t)` (a point at a share of the length) and `ends()`.
- Contacts of soft bodies are not reported as events: a game asks
  `overlap` with the cloth's layer when it needs to know; queries see a
  cloth as a body of its node without a collider [done].

## Editor [planned, CL.4]

- **Pin paint mode** for a selected cloth: a brush of `size` and value
  paints weights on the vertices of the sim mesh, shown as colours on the
  mesh; one stroke is one undo step.
- **Preview**: the "Simulate" button runs the cloth in the edited scene
  without changing the scene (like a particle preview), with reset.
- A gizmo of the sim mesh as wires; the "physics.cloth" debug channel
  shows sim vertices, pinned ones in another colour, and the wind force.

## Where the engine ends and the game begins

The engine gives cloth and soft ropes with pinning, collisions, wind,
the binding of a detailed mesh to a coarse one and the speed budget. A
flag that tears when shot, a rope a player climbs, a sail that drives a
boat by its force: the game, from the API above and the wind field.

## Phases (a commit per phase)

### CL.1 Soft bodies and a simple cloth [done]

- Soft bodies in `PhysicsWorld` (beside bodies, characters, joints and
  chains), `Cloth` on its own render mesh, pin weights and anchors,
  collisions, the run-time mesh output with a dynamic vertex buffer,
  `teleport`.
- Tests: a square cloth pinned at two corners hangs and comes to rest
  with the pinned vertices in place; a free cloth falls on a box and lies
  over it, not through; a pin weight between 0 and 1 holds the vertex
  within its distance; moving the anchor node moves the pinned vertices
  in the same step; `teleport` moves the whole cloth without stretching;
  a scene that does not run builds no soft bodies.

### CL.2 Wind, air and the budget

- Drag and lift by faces from the wind field, distance levels with
  hysteresis, the scene budget, off-screen iterations, sleep.
- Tests: a cloth pinned on one edge in a 10 m/s wind lifts to near
  horizontal and without wind hangs; drag without wind slows a falling
  cloth; a cloth beyond `reducedDistance` keeps its pose and its soft
  body is inactive; the budget freezes the farthest cloths first; a cloth
  on the border of a distance does not switch levels each frame.

### CL.3 Two meshes and ropes

- The binding of the render mesh to the sim mesh (computed once and
  cached), `Rope` with a tube mesh, "Create > Rope".
- Tests: a render vertex lying on a sim triangle follows it exactly; the
  binding is computed once per pair of mesh revisions; a rope of 2 m with
  both ends pinned 1.5 m apart sags and keeps its length within
  tolerance; a cut end (`unpin`) falls.

### CL.4 Editor and documents

- Pin paint mode, preview, presets, the debug channel; a "Cloth and
  ropes" guide, this file - [done].
- Tests (logic without the interface): a paint stroke sets the weights
  under the brush by its falloff and is one undo step; a preset sets its
  values and nothing else.
