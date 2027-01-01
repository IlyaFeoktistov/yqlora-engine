# Explosions and destruction

[Русская версия](destruction.ru.md)

Explosions that push, hurt and shake, and buildings that come apart piece
by piece: a wall gets a hole, a floor without its pillars falls, a house
with a broken base collapses into large pieces, small debris and dust.

Status marks: see [README](README.md).

## Decisions [planned]

In step 21 of the MVP, after vehicles: physics, particles, decals, audio,
wind and noise it stands on are done.

### Explosions

- **An explosion is one call.** `explode(scene, point, ExplosionSettings)`
  (and the `Explosion` component, which explodes at its node by
  `explode()` or on start) does everything an explosion does to the world,
  without game code:
  - **Push**: bodies whose colliders are within `radius` (an overlap
    query of a sphere) get an impulse away from the centre at their
    nearest point, `impulse` at the centre falling off to zero at the
    edge by `falloff` (a curve); ragdolls and soft bodies (cloth, ropes,
    through `SoftBody::addImpulse`) are pushed the same way, so a flag
    flaps and a body flies.
  - **Cover**: every body within the radius gets a share of the push and
    damage by how much of it is seen from the centre: up to `coverRays`
    rays to points of its bounds against static colliders; a body behind
    a wall gets nothing, half behind a crate gets half.
  - **Damage**: every `Health` within the radius loses `damage` by the same
    falloff and cover; every `Destructible` takes damage at its chunks
    (see below).
  - **The wave**: everything above comes to a point after its distance
    over `waveSpeed` (340 m/s by default; 0 - at once), so a far tower is
    hit a moment after a near fence.
  - **Wind**: a short radial wind zone of [wind](wind.md) at the point
    (`windSpeed`, `windSeconds`): grass, trees, cloth and smoke bow away
    from the blast and come back.
  - **Shake**: a `CameraShake` of [cameras](cameras.md) (CAM.5, done in
    this step) gets a kick by the distance to the camera (`shakeStrength`,
    `shakeRadius`).
- **`Explosive`** is a ready component for barrels, mines and grenades:
  it explodes when its `Health` reaches zero, on a hit above
  `impactThreshold` or after `fuseSeconds` once lit; explosives near an
  explosion take its damage, so a row of barrels goes off one after
  another.
- **What a game adds**: the fire ball, smoke, sound, the scorch decal and
  the crater are effects of the game, set once on `Explosive` as a prefab
  (`effect`) spawned at the point; the event `onExploded(point, settings)`
  is there for everything else (a score, a vibration, a bigger crater in
  soft ground).

### Destruction

- **Broken in the editor, not during the game.** A mesh is cut into
  chunks once, in the editor, and the chunks are stored: breaking costs
  no time in the game and looks the same every time the designer
  checked it. Cutting uses the authoring tools of NVIDIA Blast (BSD-3,
  into `licenses.txt`): Voronoi cells (even, clustered around points,
  denser near where the designer paints), slicing by planes with noise
  for planks and boards, the new inside faces capped, with UVs by planar
  projection and their own `interiorMaterial` (brick, concrete, wood
  inside). Chunks go two levels deep: a wall into blocks, a block into
  pieces.
- **A fracture is a resource** (`.yfracture`) next to the mesh: the chunks'
  geometry, their convex hulls for physics, the bonds between touching
  chunks (the area of contact, the centre) and the chunk levels. A model
  on many houses shares one fracture.
- **`Destructible`** on a node with a mesh takes a fracture (`fracture`
  field; the button "Fracture" in the inspector makes one with the cut
  settings) and turns it into a building that breaks:
  - **Support graph.** Chunks are nodes of a graph, bonds are its edges
    with `bondStrength` by their area; chunks touching static colliders or
    terrain at the start (or marked by the support brush) are supports.
    Damage takes strength from the bonds near it; a broken bond is gone;
    a group of chunks with no path to a support falls as one body (its
    hulls in one compound shape), and breaks further when it hits hard.
    Graph work is done by the Blast low level (`NvBlast`), physics by Jolt.
  - **Stress.** The weight of what stands on a bond loads it (the Blast
    stress solver on the same graph, over a few steps): a floor held by
    two pillars stands, a floor whose pillars were shot away falls, a
    tower with a broken base tips and comes down in large pieces. The
    buildings of the showcase are made of the same parts a game has:
    walls, floors, pillars.
  - **Damage** comes from explosions (by their falloff and cover, per
    chunk), from physics contacts above `impactThreshold` (a car rams
    through a wall, a falling piece breaks a floor) and from code:
    `applyDamage(point, amount, radius)` for bullets and tools.
  - **One draw call.** The intact building draws its mesh; each chunk is a
    joint of it, as in a skinned mesh, and a chunk that fell follows its
    body, so a house in a thousand pieces is still one mesh. The static
    collider is a compound of the intact chunks' hulls (a mutable compound
    of Jolt), losing the ones that fell.
  - **Debris.** The smallest chunks (below `debrisSize`) do not stay: they
    fall as bodies that do not collide with each other, fade after
    `debrisLifetime` and return to a pool; the project limits
    `maxDebris` and `maxFallenChunks` keep the oldest out, so a long fight
    does not eat the frame.
  - **The world follows.** Fallen chunks and an opened wall update the
    navigation map: the building is a moving obstacle of
    [navigation](navigation.md) over its changed tiles, so characters
    walk through a new hole and around a heap.
  - **Saving**: `state()` gives the broken bonds and the positions of
    large fallen chunks, `restore(state)` puts them back, so a game saves a
    ruined village.
- **Ready effects**: `DestructionEffects` next to `Destructible` spawns
  dust and pieces (particle prefabs by the chunk's physics material) and
  plays the break and fall sounds by size; without it the events
  `onChunkBroken(chunk, point, size)` and `onCollapsed()` are there for a
  game's own.

## Where the engine ends and the game begins

The engine cuts, holds, breaks and collapses, pushes and hurts by an
explosion, and gives events. Which weapons a game has, how much a wall
can take, what a fire ball looks and sounds like, and the rules of a
level (what may be destroyed at all) are the game.

## From code

- `explode(scene, point, settings)`; `Explosion`: every property,
  `explode()`; `Explosive`: every property, `light()`, `detonate()`,
  `onExploded`.
- `Destructible`: every property, `applyDamage(point, amount, radius)`,
  `chunkCount()`, `brokenShare()`, `state()`, `restore(state)`,
  `repair()`, `onChunkBroken`, `onCollapsed`.
- `FractureSettings` and `fracture(mesh, settings)` for tools of a game.

## Phases (a commit per phase)

### DS.1 Explosions

- `explode`, `Explosion`, `ExplosionSettings` (push with falloff, cover by
  rays, damage to `Health`, the wave, the radial wind, soft bodies and
  ragdolls), `Explosive` with chains, `CameraShake` (CAM.5 of cameras).
- Tests: a box at half the radius gets half the impulse of the falloff
  curve, a box past the radius nothing; a box behind a wall gets nothing,
  one behind a low wall half; `Health` loses damage by the same curve; a
  box 34 m away is pushed 0.1 s after the explosion; three barrels in a
  row go off one after another; the camera shake fades with distance.

### DS.2 Fracture

- NVIDIA Blast built for Linux and Windows (MinGW), `fracture()` (Voronoi,
  clustered, slicing with noise), caps and `interiorMaterial`, two levels,
  the `.yfracture` resource, the button "Fracture" with the settings and
  an exploded preview slider in the inspector.
- Tests: the chunks of a box are closed, do not overlap and their volumes
  add up to the box within 1%; the same seed gives the same chunks; bonds
  join exactly the touching chunks; a second level splits each chunk.

### DS.3 Breaking

- `Destructible`: the support graph, supports from static colliders and
  terrain, damage from explosions, contacts and code, falling groups as
  compound bodies, the mutable static compound, one draw call by chunk
  joints, debris with the pool and the project limits, navigation update,
  `state()` and `restore()`.
- Tests: an explosion near a wall breaks only the bonds within its radius;
  a hole through a wall leaves the rest standing; a group cut off from the
  supports falls and one touching them stays; a car at speed breaks
  through a thin wall and not through a thick one; debris past
  `maxDebris` removes the oldest; `restore(state())` gives the same
  building; the same at 20 to 240 frames a second.

### DS.4 Stress and collapse

- The Blast stress solver on the graph, `bondStrength` by area and
  material, the collapse of floors and towers, the support brush.
- Tests: a slab on four pillars stands, on one pillar at the edge it
  breaks, with no pillars it falls; a tower whose base is broken on one
  side falls to that side; a building left alone stays standing for a
  minute without creeping.

### DS.5 Editor and effects

- `DestructionEffects` (dust and sounds by material), the debug channel
  `physics.destruction` (bonds coloured by stress, supports), the "Hit
  here" test in the editor, "Create > Destructible > Wall, House".
- Tests: a broken chunk of concrete spawns the concrete dust prefab; the
  test hit in the editor does not change the saved scene.

### DS.6 The corner of the showcase

- A quarter of the showcase world with houses of brick, wood and concrete
  to break: barrels and mines, a grenade throw, a car to ram a wall, a
  tower to bring down; signs with hints, as in every corner.

### DS.7 Documents

This file (marks [done]), cameras (CAM.5), physics (explosions), the
guide "Explosions and a house that falls down", README.
