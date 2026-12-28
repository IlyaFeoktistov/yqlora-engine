# Decals

[Русская версия](decals.ru.md)

Pictures projected onto surfaces: bullet holes, blood, dirt, scorch marks,
road markings, posters on a wall, footprints, skid marks.

Status marks: see [README](README.md).

## Decisions

- **Applied in the surface shader, before lighting** **[done]**. The
  renderer is forward and OpenGL 3.3 has no compute shaders, so a decal is
  not painted over the lit picture (it would be lit wrong and could not
  change roughness or normals). Extract puts the decals of the frame
  (`FrameData::decals`, at most 128: by priority, then nearer to the
  camera) into the `Decals` block, and `assignDecals` gives each draw item
  the decals whose boxes touch its bounds and whose layers hold it (at
  most 16, in the order of blending: lower priority first, at equal
  priority the larger box first, so a bullet hole lies over a dirt
  patch); their numbers go into the `Object` block a byte each.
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
- **Many short-lived decals** (bullet holes, blood) come from a pool:
  `decals().spawn(material, position, normal, size, seconds)` places one
  without a node, with a limit (`maxDecals` in Graphics, the oldest fade
  out first) and a fade at the end of life; a decal on a moving body
  follows it (attached to its node).
- **Particles leave decals**: the `Collision` module of particles can
  spawn a pool decal where a particle hits (rain drops, sparks, blood
  spray), with a chance and a limit per second.
- **Static decals are cheap**: decals that do not move are put into the
  lists of the static items once when the scene loads, not every frame.
- Baked lighting sees decals with their base colour (the light map is
  baked with them).

## Where the engine ends and the game begins

The engine projects decals, pools them and gives the decal shader. Which
marks a game leaves, when and how long they stay is the game: its decal
materials and calls of `spawn` from weapons, footsteps and wheels.

## From code

- `Decal`: every property, `fadeOut(seconds)`.
- `decals().spawn(...)` returns a handle: `remove`, `alive`;
  `decals().clear()` (a new round).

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

### DC.2 The pool and moving surfaces

- `decals().spawn`, the limit and fading of the oldest, the end of life,
  following a moving node, static decal lists cached once.
- Tests: spawning past the limit removes the oldest; a decal fades out
  over its last part of life and is removed; a decal on a moving box moves
  with it; static decals are not rebuilt in frames without changes.

### DC.3 Particles and the editor

- Decals from the `Collision` module of particles; the gizmo of the box,
  "Create > Decal" and the decal material template.
- Tests: a particle hitting a plane leaves a decal at the hit point with
  its normal; the limit per second is kept.

### DC.4 Documents

This file (marks [done]), rendering (decals in the surface shader),
materials (the decal shader), the guide "Bullet holes and dirt", README.
