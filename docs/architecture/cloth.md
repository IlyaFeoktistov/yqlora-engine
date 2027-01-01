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
- **Soft bodies share a base and a plan** [done]. `Cloth` and `Rope`
  derive from `SoftBody` (its properties: stiffness, damping, material,
  air, budget, layers; its API: `teleport`, `addImpulse`, the particles,
  the level). A type gives the world a plan (`SoftBodyPlan`): particles at
  rest and their masses, faces (Jolt builds stretch, shear and bend from
  them) or explicit edges, the pins and joints, the lines the air blows
  on, the drawn mesh and how particles pose it, and the resources it is
  made of. `PhysicsSoftBodies` builds a Jolt soft body from any plan and
  does the rest (skinning, air, budget, drawing) the same for all. A
  rebuild with the same resources and particle count keeps the particles,
  while constraints and pins still come from the rest pose.
- **Two meshes** [done]. The simulation runs on a coarse mesh (`simMesh`,
  a few hundred vertices, in the same node axes); the render mesh (any
  detail) is bound to it once: each render vertex keeps the triangle of
  the sim mesh nearest to it, the barycentric coordinates of the nearest
  point on it, and its offset, normal and tangent in the frame of that
  point. The frame's normal is interpolated from the particle normals and
  its first axis runs along the triangle's first edge, so the frame turns
  smoothly over the cloth and the detailed mesh does not crease along the
  coarse edges. Each frame the render vertices are placed from the
  frames. So a detailed cape costs the simulation of a simple one. Without
  a `simMesh` the render mesh is simulated itself (a flag, a towel). The
  search is brute force with a bounding sphere per triangle to skip far
  ones. The binding is kept per pair of mesh revisions in
  `ClothBindingCache` of `PhysicsRuntime`, shared by the edited scene and
  Play, not in the scene.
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
- **Wind and air** [done] from [wind](wind.md): before each step the
  force on a face is `0.5 * airDensity * dragCoefficient * area * (vRel .
  n) * |vRel . n|` along its normal, where `vRel` is the wind (times
  `windInfluence`) minus the face's velocity, plus a lift across the flow,
  toward the side of the face it blows on, `0.5 * airDensity *
  liftCoefficient * area * |vRel|^2 * cos * sin` of the angle between the
  flow and the normal. The wind is sampled at the particles (there are
  fewer of them than faces), a face takes the mean of its corners. A third
  of the force goes to each corner as a change of its velocity (Jolt lets
  the vertices of a soft body be changed between steps); the change is
  capped at the particle's speed relative to the air, so a light cloth in
  a storm does not overshoot the wind and jitter. Air drag works without
  wind too (a cape lifts when running, a falling sheet slows to about 2
  m/s). `airDensity` is a setting of the Physics section, 1.225 kg/m3 by
  default. Wind wakes a sleeping cloth.
- **The budget of speed** [done]. Levels are given after the bodies are
  built, before each step, from the main camera (`RenderSystem::mainCamera`;
  without a camera every cloth is near).
  - `maxVertices` per cloth: a cloth with more particles does not simulate
    at all (a warning once): a guard against an accidentally detailed
    mesh. A project limit (`Physics.clothBudget`, 8192) of simulated
    particles in the scene: places go by nearness to the camera, and once
    a cloth does not fit, it and all farther ones freeze, even small ones.
  - **By distance** from the camera to the sphere around the particles:
    within `simulateDistance` a cloth runs with its `iterations`; up to
    `reducedDistance` with `reducedIterations` (Jolt's iteration count is
    per soft body); farther it freezes. A level moves its border by 10%
    (`kClothDistanceHysteresis`): a cloth leaves at `border * 1.1` and
    comes back at `border * 0.9`, so on the border it does not switch
    every frame.
  - **Frozen**: the soft body is deactivated (again each step, whatever
    touched it), the drawn mesh keeps its last pose in the node's axes and
    so rides rigidly with the node, `vertexPosition` moves with it too.
    Thawing carries the particles by the node's move since freezing, like
    `teleport`.
  - **Off screen** a cloth runs with `reducedIterations`. Physics does not
    know the window, so "on screen" is a cone around the camera's view
    that holds the corner of a 21:9 frame (`kWidestScreenAspect`): a
    visible cloth is never taken for an invisible one.
  - **Sleep**: Jolt's own sleep of a soft body that stopped; wind and a
    moved anchor wake it.
  - GPU simulation is Jolt's (its compute backends, off in the build now)
    and comes later behind the same component.
- **Ropes are soft bodies of one line** [done]. `Rope` is a line of
  `segments + 1` particles with explicit edges: stretch between
  neighbours, bend across one particle (a distance, as with cloth), rest
  lengths from `length`, not from where the particles lie, so a rope
  longer than the distance between its ends sags. Long range attachments
  go by the shortest path over the edges (Dijkstra) to the nearest pinned
  end. The air blows on each segment as on a cylinder of the rope's
  diameter, with the part of the flow across it. It is drawn as a tube (a
  run-time mesh of the rope with `radius` and `sides`, transported frames
  without twist, caps on the ends, `u` around, `v` along in
  circumferences). The rope owns its tube and draws it at rest in the
  edited scene; while it runs, the world writes the same mesh and gives it
  the rest pose back when it stops. A rope that must pull bodies hard (a
  crane, a tow) is a [body chain](physics.md#body-chains-done) or
  `DistanceJoint`; a soft rope hangs and wraps, it does not lift a truck.

## Cloth (`Cloth`)

On a `Node3D` with a `MeshRenderer` (`requiresComponent`); the source is
the renderer's `mesh`.

- `pinWeights` (painted; past the end of the list vertices are free) and
  `anchors` (groups of vertices and the node each follows) [done], both
  hidden in the inspector; `pinDistance` (the slack of weights between 0
  and 1) [done]. `simMesh` (empty means the render mesh) [done].
- Material of the cloth [done]: `stretchStiffness`, `shearStiffness`,
  `bendStiffness` (0 to 1, see above), `massPerArea` (kg per square
  metre), `damping` (the share of speed lost per second), `material` (friction
  and restitution; empty means the project default; Jolt combines a soft
  body contact without parts, so the other body gives the material of its
  first convex shape),
  `thickness` (the collision radius of vertices). `selfCollision`
  [planned]: Jolt's soft bodies do not collide with themselves.
- Air [done]: `dragCoefficient` (1), `liftCoefficient` (0.5),
  `windInfluence` (1).
- Budget [done]: `iterations` (8), `reducedIterations` (3),
  `simulateDistance` (30 m), `reducedDistance` (80 m), `maxVertices`
  (4096); `frozen()` and `activeIterations()` tell the level now.
- `collisionLayers` (the layers it collides with, on top of the project's
  layer matrix) and `collideWithCharacters` [done]: Jolt asks the soft
  body contact listener of the world about each body a cloth meets.
- **Presets** [done]: "Flag", "Curtain", "Cape", "Sail", "Net" set the fields
  above at creation; afterwards they are ordinary values.

## Rope (`Rope`) [done]

On a `Node3D` with a `MeshRenderer` (its material colours the tube).

- `length`, `segments`, `radius`, `sides`, `massPerLength`, and the
  `SoftBody` fields.
- At rest the rope lies from its node to `endPosition` (in the node's
  axes) when the end is pinned, or along the node's forward (`-Z`) for
  `length` when it is free. `pinStart` and `pinEnd` pin the ends;
  `startNode` and `endNode` are what the pinned ends follow (a body, a
  post), keeping their place relative to it; empty means the rope node.
  Turning `pinEnd` off cuts the rope.
- "Create > Rope" in the scene tree: start and end as numbers or picked
  in the scene view, a slack (the share the rope is longer than the
  distance), the radius, the segment length and which ends to pin. A
  pinned end over a body follows that body (`bodyNodeAt`, as with
  "Create > Chain"), one undo step.

## From code

- [done] All properties above; `pin(vertex, node)` (an empty node or the
  cloth's own is the cloth's node), `unpin(vertex)`, `pinWeight` and
  `setPinWeight` (tearing a flag off its pole, cutting a rope's end; a
  change rebuilds the soft body and keeps its particles);
  `addImpulse(position, impulse, radius)` (a hit on a curtain);
  `teleport()` (the cloth jumps with its node and does not drag across
  the world); `vertexPosition(i)` and `vertexCount()` (after the last
  step; 0 outside a running scene).
- [done] `Rope::point(t)`: the point at a share of the length, over the
  particles after the last step, at rest outside a running scene.
- Contacts of soft bodies are not reported as events: a game asks
  `overlap` with the cloth's layer when it needs to know; queries see a
  cloth as a body of its node without a collider [done].

## Editor [done]

The logic is `ClothEditing` of the session (no interface in it), the
inspector and the `ClothGizmo` of the scene view draw it.

- **Pin paint mode** for a selected cloth ("Paint pinning" in its
  inspector): a ball brush of `size` metres at the point of the cloth
  under the cursor pulls the pin weights of the particles in the ball
  toward its value by a smooth falloff (the full value in the middle,
  nothing at the edge). Particles are shown as dots from the pinned colour
  to the free one; one stroke is one undo step (a component snapshot
  committed with `commitComponentEdit`); `[` and `]` change the size, Esc
  ends the mode. Free weights at the end of the list are dropped.
- **Preview**: "Simulate" in the inspector of a soft body runs the soft
  bodies of the selected node in the edited scene without Play and without
  changing the scene; "Reset" starts from the rest pose again; a change of
  the selection or Play stops it, and the drawn mesh returns to rest. The
  world of the edited scene does not step: a previewed body is built
  although the scene does not play and steps by itself with Jolt's
  `SoftBodyMotionProperties::CustomUpdate` at the scene's fixed step (at
  most 4 steps a frame), colliding with the bodies of the scene without
  moving them.
- **Presets**: "Preset" in the inspector, one undo step.
- A gizmo of the sim mesh as wires (when the cloth has its own); the
  "physics.cloth" debug channel shows the particles, the pinned ones in
  another colour, and arrows of the acceleration the air gave them on the
  last step.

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

### CL.2 Wind, air and the budget [done]

- Drag and lift by faces from the wind field, distance levels with
  hysteresis, the scene budget, off-screen iterations, sleep.
- Tests: a cloth pinned on one edge in a 10 m/s wind lifts to near
  horizontal and without wind hangs; drag without wind slows a falling
  cloth; a cloth beyond `reducedDistance` keeps its pose and its soft
  body is inactive; the budget freezes the farthest cloths first; a cloth
  on the border of a distance does not switch levels each frame.

### CL.3 Two meshes and ropes [done]

- The binding of the render mesh to the sim mesh (computed once and
  cached), `Rope` with a tube mesh, "Create > Rope".
- Tests: a render vertex lying on a sim triangle follows it exactly; the
  binding is computed once per pair of mesh revisions; a rope of 2 m with
  both ends pinned 1.5 m apart sags and keeps its length within
  tolerance; a cut end (`unpin`) falls.

### CL.4 Editor and documents [done]

- Pin paint mode, preview, presets, the debug channel; a "Cloth and
  ropes" guide, this file - [done].
- Tests (logic without the interface): a paint stroke sets the weights
  under the brush by its falloff and is one undo step; a preset sets its
  values and nothing else.
