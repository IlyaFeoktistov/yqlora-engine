# ECS: mass objects

[Русская версия](ecs.ru.md)

A second layer of the scene for thousands of objects of one kind: crowds,
strategy units, bullets, projectiles, flocks, debris. An entity is a
number, a component is plain data stored contiguously with the data of
other entities that have the same set of components, a system is a
function that runs over them in a batch and can split the work between
threads. The node tree stays what it was: the level, the editor, prefabs
and unique objects. Comes after the MVP, after [particles](particles.md):
rendering builds on their instancing (P.1).

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

- **A second layer, not a replacement for the tree.** A node with object
  components is convenient where an object is one of a kind and edited by
  hand: the inspector, handles, prefabs with overrides, events bound in
  the inspector. ECS wins where there are thousands of objects and the
  same thing is done to them every frame. The rule for a game: unique and
  edited means nodes, mass means ECS. Everything that already works on
  nodes stays as it is.
- **A ready library** - [flecs](https://github.com/SanderMertens/flecs)
  (MIT, C99 with a C++ API): queries, systems with order and phases,
  multithreading, relationships between entities (parent, "belongs to",
  "targets"), entity prefabs, a debug view of the world. Added through
  FetchContent, like the other dependencies.
- **The flecs API is not hidden.** A game writes systems and queries on
  the flecs C++ API directly (`scene.system<EcsWorld>().world()`): a
  wrapper would repeat it without adding anything. The engine gives its
  own components and bridges to rendering, physics, prefabs and the
  editor.
- **One world per scene.** `EcsWorld` is a scene system: each scene has
  its own flecs world, the Play copy gets its own and destroys it on
  Stop.
- **Time is scene time.** The engine does not call `world.progress()`:
  flecs phases run at frame stages (see [frame](frame.md#one-frame-done)) -
  `FixedUpdate` at every fixed step before the physics step, `Update`
  after the components' `onUpdate`, `LateUpdate` after `onLateUpdate`.
  Systems get game time with its scale and pause; `unscaled` marks systems
  that run during pause too.
- **Threads.** The number of flecs worker threads is in the project
  settings (0 means the number of cores minus one). A system marked
  multithreaded is split between them; only single-threaded systems
  (they run on the main thread) touch the node tree, physics and
  rendering, which a debug build checks.

## Components and reflection

- **One source.** An ECS component is a plain struct that a module
  registers in the engine type registry (`registerEcsComponent<T>()` with
  properties, like node components); from the registry the engine
  registers it in flecs. So the editor shows its fields and serialization
  writes them, without a second description.
- **Hot reload** of the game module: before unloading, the data of the
  module's components is written through reflection, after loading it is
  read into the new types (by property names, like node components); the
  module registers its systems again.
- **References** to entities are kept as `flecs::entity` with a
  generation: a destroyed entity gives an empty reference, not a stranger
  in its place.

## Bridges to the engine

- **Placement**: the engine components `Position`, `Rotation`, `Scale`
  and `WorldMatrix`; a multithreaded engine system computes `WorldMatrix`
  taking the parent along the `ChildOf` relationship into account. The ECS
  hierarchy is its own and does not mix with the node tree.
- **Rendering**: `MeshInstance` (a mesh and a material). Extract gathers
  visible entities by mesh and material pair and draws each pair with one
  instanced call (instancing from P.1) - in the main pass and in shadows;
  culling against the camera frustum by mesh bounds.
- **Physics**: `PhysicsBody` (motion kind, shape, mass, layer) creates a
  Jolt body in the scene's physics world; the body pose after a step is
  written to `Position` and `Rotation`. Queries and contacts name the
  entity (`RaycastHit::entity`, `Collision::entity`) next to the node,
  which is empty for an entity.
- **Prefabs**: a `.yprefab` is baked into a flecs entity prefab (`IsA`) -
  node components are translated by converters: `Transform3D` ->
  `Position`, `Rotation`, `Scale`; `MeshRenderer` -> `MeshInstance`;
  `RigidBody` with colliders -> `PhysicsBody`. The game module registers
  converters for its own components. A component without a converter is
  an error in the log, once, with its name. From code: `spawn(prefab,
  pose)` and `spawnMany(prefab, poses)`; the `EcsSpawner` component on a
  node creates entities from a prefab without code (count, area, rate).
- **Scripts**: systems are C++ of the game module. From Luau (after Luau) -
  queries and entity operations for logic that does not need speed; mass
  systems stay in C++.

## Editor

- An "ECS" panel during Play: entity counts by component set
  (archetype), systems with their time per frame, finding an entity by a
  component. The selected entity is shown in the inspector through
  reflection, its fields can be edited.
- Entities are not saved in a `.yscene`: the scene in the editor is the
  node tree, entities appear in the game (from an `EcsSpawner`, code or
  baking). Saving their state between runs is the game's business (see
  [build](build.md)); reflection gives reading and writing components for
  it.

## Where the engine ends and the game begins

The engine gives a flecs world per scene, built into the frame and scene
time, threads, placement, rendering and physics components, prefab baking
and the spawner, and a view in the editor. The game decides what is mass
(which objects leave the tree for ECS), writes its own components and
systems - crowd movement, unit behaviour, bullet damage - and their
order.

## Phases (a commit per phase)

### ECS.1 World and frame

- flecs in the build, `EcsWorld`, phases at frame stages, game time,
  threads from the project settings.
- Tests: a `FixedUpdate` phase system runs as many times as fixed steps
  were accumulated; pause stops systems except `unscaled` ones; the Play
  copy gets its own world and the editor scene world does not change; a
  multithreaded system gives the same result as a single-threaded one;
  touching the node tree from a multithreaded system is caught in a debug
  build.

### ECS.2 Reflection and placement

- `registerEcsComponent`, data carried over a hot reload, `Position`,
  `Rotation`, `Scale`, `WorldMatrix`, `ChildOf`.
- Tests: component fields are visible through the registry and are
  written and read; a module reload keeps the data; a child's
  `WorldMatrix` follows the parent; a destroyed entity gives an empty
  reference.

### ECS.3 Rendering (after P.1)

- `MeshInstance`, gathering in Extract, instanced calls, shadows,
  culling.
- Tests: 10000 entities with one mesh and material make one instanced
  call per view; an entity outside the camera frustum is not in the call;
  on OpenGL the instances are visible in their places and cast shadows.

### ECS.4 Physics

- `PhysicsBody`, the pose after a step, the entity in queries and
  contacts.
- Tests: a falling entity body lands on a floor node; a ray hits an
  entity and names it; a contact of two entities comes with both.

### ECS.5 Prefabs, spawner, editor, documents

- Prefab baking and converters, `spawn`, `spawnMany`, `EcsSpawner`, the
  "ECS" panel, the "Mass objects" guide with a measurement (10000 moving
  objects as nodes and in ECS, frame time); this file - [done].
- Tests: a baked prefab gets components by the converters; a component
  without a converter gives one error in the log; `EcsSpawner` creates the
  given count within its area; the inspector edits a field of the
  selected entity.
