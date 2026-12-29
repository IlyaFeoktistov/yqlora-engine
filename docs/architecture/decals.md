# Decals

[Русская версия](decals.ru.md)

Pictures projected onto surfaces: bullet holes, blood, dirt, scorch marks,
road markings, posters on a wall, footprints, skid marks.

Status marks: see [README](README.md).

## Decisions

- **Applied in the surface shader, before lighting** **[done]**. The
  renderer is forward and OpenGL 3.3 has no compute shaders, so a decal is
  not painted over the lit picture (it would be lit wrong and could not
  change roughness or normals). Extract takes the decals of the frame
  (`FrameData::decals`, at most 8192: by priority, then nearer to the
  camera) and puts them in the order of blending: lower priority first,
  at equal priority the larger box first, so a bullet hole lies over a
  dirt patch.
- **A grid of decals in the world** **[done]** (`DecalGrid.hpp`). Space is
  cut into cubes of 2 m, a cube hashes into one of 16384 buckets, and a
  bucket holds the numbers of the decals whose boxes touch any of its
  cubes, ascending (the number is the place in the order of blending). A
  decal wider than 512 cubes goes into a shared bucket every pixel reads.
  The grid does not depend on the camera: one for every view of the frame
  (cameras, GI probes, reflections), and `DecalGridCache` keeps it while
  the boxes and priorities of the decals stay the same, so still decals
  are laid out once. `DecalTable` puts the decals into a texture (six
  integers each: the axes of the box, opacity and layer of the picture,
  what it changes, its layers) every frame and the grid into another
  texture when it changes. A pixel takes the bucket of its cube and the
  shared one and merges them by number, so its cost is the decals near
  it, not all decals of the frame, and there is no limit per mesh;
  terrains get decals too. The `Object` block carries the layer of the
  object as a bit: a decal lies on it if its layers hold that bit.
  `shade()` and the toon lighting call `applyDecals` (`decals.glsl`),
  which blends them into the surface (base colour, normal, roughness,
  metallic, emission) before the light loop. Lighting, shadows,
  reflections and GI probes then treat the decal as part of the surface. A
  game's surface shader with its own lighting calls `applyDecals` before
  it.
- **A decal is a component and a material** **[done]**. `Decal` on a
  `Node3D`: the box of projection (`size`, it projects along -Z of the
  node), `material` (a material of a decal shader), `opacity`,
  `angleFade` (a surface turned away from the projection fades the decal,
  so it does not stretch down a wall side: full strength while the cosine
  of the angle is at least `angleFade`, gone at 90 degrees; 0 - no fade),
  `priority`, a layer mask of what it lands on (not on characters, for
  example). A decal shader includes `<yqlora/decal.glsl>` and writes one
  function, `DecalSurface decalSurface(vec2 uv)` - colour with coverage,
  normal, roughness, metallic, emission colour. It does not run every
  frame: `DecalAtlas` bakes it into a layer of three texture arrays of 512
  x 512 (colour and coverage, surface, emission) when the material, its
  shader or a texture changes, so any number of decal materials costs
  three bindings and a game can write procedural decals. What a decal
  changes is the numbers of its material - `affectsColor`,
  `affectsNormal`, `affectsRoughness`, `affectsMetallic` (the mask per
  channel) and `emissionIntensity`. The built-in `Decal` shader takes a
  colour, normal, ORM and emission map.
- **Many short-lived decals** (bullet holes, blood) come from a pool
  **[done]**: `DecalSystem::spawn(material, position, normal, size,
  seconds, options)` places one without a node on a surface point with its
  outward normal (options: a turn of the picture around the normal, the
  node it rides on, opacity, angle fade, priority, layers, the replace
  share). A new decal replaces the pool decals of its material whose
  centres are closer than `replaceShare` (0.5 by default) of its larger
  side: a burst into one spot does not pile mark on mark; 0 lets them
  pile up (blood). At most
  `maxDecals` of the Graphics section (256 by default) live at once:
  beyond it the oldest fade out over 0.3 s; at the end of its life a decal
  fades over a quarter of its life, at most a second. Time is game time
  (it stops on pause). A decal attached to a node (the crate that was hit)
  keeps its place in the axes of the node, moves with it and goes away
  with it.
- **Particles leave decals** **[done]**: the `Collision` module of
  particles with a decal material (`decal`) spawns a pool decal where a
  particle hits (rain drops, sparks, blood spray): on the surface point
  with its normal, `decalSize` across, living `decalLifetime`, turned at
  random around the normal; `decalChance` of the hits leave one, at most
  `decalsPerSecond` per emitter (the allowance builds up for at most a
  second, so a lull does not end in a burst of marks); a new mark replaces
  earlier ones closer than `decalReplaceShare` of its side.
- **In the editor** **[done]**: "Create > Decal" in the scene tree puts a
  decal on the surface the scene view looks at, projecting into it (on the
  ground, projecting down, if the view misses every surface), with the
  built-in material `Default Decal` (a dark soft spot), so it is seen at
  once; the gizmo of a selected decal is its box and an arrow along the
  projection. In Files, "Decal Material" makes a material that starts as a
  copy of `Default Decal` and "Decal Shader" a decal shader from its
  template.
- **[planned, with baked lighting]** Baked lighting sees decals with
  their base colour (the light map is baked with them). Live GI probes
  already see them: a probe capture draws surfaces through `shade()`.

## Where the engine ends and the game begins

The engine projects decals, pools them and gives the decal shader. Which
marks a game leaves, when and how long they stay is the game: its decal
materials and calls of `spawn` from weapons, footsteps and wheels.

## From code

- `Decal`: every property, `fadeOut(seconds)` (fades over game time, then
  switches the component off), `fadeFactor()`.
- `scene.system<DecalSystem>()->spawn(...)` returns a handle: `remove`,
  `alive`; `clear()` (a new round), `count()`.

## Phases (a commit per phase)

### DC.1 Projection in the surface shader [done]

- `Decal`, the decal shader template and `decals.glsl`, the atlas array,
  the decal lists of draw items in Prepare, blending of each channel with
  its mask, `angleFade`, the layer mask.
- Tests (on OpenGL with readPixels): a red decal on a white plane colours
  exactly its box; a decal that changes only roughness leaves the colour
  unchanged; a surface at 90 degrees to the projection with `angleFade`
  gets nothing; an object outside the layer mask gets nothing; a decal
  under a light is lit like the surface (its brightness follows the
  light).

### DC.2 The pool and moving surfaces [done]

- `decals().spawn`, the limit and fading of the oldest, the end of life,
  following a moving node, static decal lists cached once.
- Tests: spawning past the limit removes the oldest; a decal fades out
  over its last part of life and is removed; a decal on a moving box moves
  with it; static decals are not rebuilt in frames without changes.

### DC.3 Particles and the editor [done]

- Decals from the `Collision` module of particles; the gizmo of the box,
  "Create > Decal" and the decal material template.
- Tests: a particle hitting a plane leaves a decal at the hit point with
  its normal; the limit per second is kept.

### DC.4 Documents [done]

This file (marks [done]), rendering (decals in the surface shader),
materials (the decal shader), the guide "Bullet holes and dirt", README.
